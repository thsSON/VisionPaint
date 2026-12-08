#include "pch.h"
#include "MyPaint.h"
#include "MyPaintDlg.h"
#include "ImageProc/Geometry.h"
#include "UI/ResizeDlg.h"
#include "Utils/ImageIO.h"

#include <chrono>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    constexpr int kDefaultCanvasWidth = 800;
    constexpr int kDefaultCanvasHeight = 600;
    constexpr int kMinWindowWidthDip = 480;
    constexpr int kMinWindowHeightDip = 360;

    enum StatusPart
    {
        kStatusCursor,
        kStatusCanvasSize,
        kStatusMessage,
        kStatusPartCount,
    };
}

BEGIN_MESSAGE_MAP(CMyPaintDlg, CDialog)
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_WM_CLOSE()
    ON_WM_INITMENUPOPUP()
    ON_COMMAND(ID_FILE_NEW, &CMyPaintDlg::OnFileNew)
    ON_COMMAND(ID_FILE_OPEN, &CMyPaintDlg::OnFileOpen)
    ON_COMMAND(ID_FILE_SAVE, &CMyPaintDlg::OnFileSave)
    ON_COMMAND(ID_FILE_SAVE_AS, &CMyPaintDlg::OnFileSaveAs)
    ON_COMMAND(ID_APP_EXIT, &CMyPaintDlg::OnAppExit)
    ON_COMMAND(ID_EDIT_UNDO, &CMyPaintDlg::OnEditUndo)
    ON_COMMAND(ID_EDIT_REDO, &CMyPaintDlg::OnEditRedo)
    ON_COMMAND(ID_IMAGE_BACKGROUND_COLOR, &CMyPaintDlg::OnImageBackgroundColor)
    ON_COMMAND(ID_IMAGE_TRANSPARENT_BACKGROUND, &CMyPaintDlg::OnImageTransparentBackground)
    ON_COMMAND(ID_IMAGE_RESIZE, &CMyPaintDlg::OnImageResize)
    ON_COMMAND(ID_IMAGE_ROTATE_RIGHT, &CMyPaintDlg::OnImageRotateRight)
    ON_COMMAND(ID_IMAGE_ROTATE_LEFT, &CMyPaintDlg::OnImageRotateLeft)
    ON_COMMAND(ID_IMAGE_ROTATE_180, &CMyPaintDlg::OnImageRotate180)
    ON_COMMAND(ID_IMAGE_FLIP_HORIZONTAL, &CMyPaintDlg::OnImageFlipHorizontal)
    ON_COMMAND(ID_IMAGE_FLIP_VERTICAL, &CMyPaintDlg::OnImageFlipVertical)
END_MESSAGE_MAP()

CMyPaintDlg::CMyPaintDlg(CWnd* pParent) : CDialog(IDD_MYPAINT_DIALOG, pParent)
{
    m_hIcon = AfxGetApp()->LoadStandardIcon(IDI_APPLICATION);
}

void CMyPaintDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialog::DoDataExchange(pDX);
}

BOOL CMyPaintDlg::OnInitDialog()
{
    CDialog::OnInitDialog();

    SetIcon(m_hIcon, TRUE);
    SetIcon(m_hIcon, FALSE);

    m_hAccel = ::LoadAccelerators(AfxGetResourceHandle(), MAKEINTRESOURCE(IDR_ACCEL));

    if (!m_document.New(kDefaultCanvasWidth, kDefaultCanvasHeight))
        ShowError(L"캔버스를 만들지 못했습니다.");
    for (int i = 0; i < kToolCount; ++i)
        m_tools[static_cast<size_t>(i)] = CreateTool(static_cast<ToolId>(i));

    m_statusBar.Create(WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, CRect(0, 0, 0, 0), this, IDC_STATUSBAR);

    m_toolPanel.Create(this, IDC_TOOLPANEL);
    m_toolPanel.SetSettings(&m_toolSettings);
    m_toolPanel.onToolSelected = [this](ToolId tool) { SelectTool(tool); };
    m_toolPanel.onEditBackground = [this]() { OnImageBackgroundColor(); };
    m_toolPanel.SetBackgroundPreview(m_document.Background());

    m_canvas.Create(this, IDC_CANVAS);
    m_canvas.SetDocument(&m_document);
    m_canvas.SetToolSettings(&m_toolSettings);
    m_canvas.onCursorMoved = [this](bool inside, CPoint pt) { UpdateCursorStatus(inside, pt); };
    m_canvas.onCanvasChanged = [this]() { OnCanvasEdited(); };
    m_canvas.onColorPicked = [this]() { OnColorPicked(); };

    SelectTool(ToolId::Pencil);

    // 명령줄로 받은 파일을 연다. (탐색기에서 exe에 그림을 끌어다 놓는 경우 등)
    if (__argc > 1)
    {
        CString error;
        if (m_document.Open(__wargv[1], error))
            OnDocumentReplaced();
        else
            ShowError(error);
    }

    SetInitialWindowPlacement();
    RecalcLayout();
    UpdateTitle();
    UpdateCanvasSizeStatus();

    return TRUE;
}

BOOL CMyPaintDlg::PreTranslateMessage(MSG* pMsg)
{
    // 그리는 중 Esc: 지금 획을 취소한다.
    if (pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_ESCAPE && m_canvas.IsStroking())
    {
        m_canvas.CancelStroke();
        return TRUE;
    }

    // 대화 상자는 단축키 테이블을 자동으로 처리하지 않으므로 직접 변환한다.
    if (m_hAccel != nullptr && pMsg->message >= WM_KEYFIRST && pMsg->message <= WM_KEYLAST
        && ::TranslateAccelerator(m_hWnd, m_hAccel, pMsg))
    {
        return TRUE;
    }
    return CDialog::PreTranslateMessage(pMsg);
}

int CMyPaintDlg::Scale(int dip) const
{
    const UINT dpi = GetSafeHwnd() != nullptr ? ::GetDpiForWindow(m_hWnd) : 96;
    return ::MulDiv(dip, static_cast<int>(dpi), 96);
}

void CMyPaintDlg::SetInitialWindowPlacement()
{
    MONITORINFO mi{ sizeof(mi) };
    ::GetMonitorInfo(::MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST), &mi);
    const CRect work(mi.rcWork);

    const int width = work.Width() * 3 / 4;
    const int height = work.Height() * 3 / 4;
    SetWindowPos(nullptr, work.left + (work.Width() - width) / 2, work.top + (work.Height() - height) / 2,
                 width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

void CMyPaintDlg::RecalcLayout()
{
    if (m_canvas.GetSafeHwnd() == nullptr || m_statusBar.GetSafeHwnd() == nullptr
        || m_toolPanel.GetSafeHwnd() == nullptr)
        return;

    // 상태 표시줄은 WM_SIZE를 받으면 스스로 부모 창 아래쪽에 붙는다.
    m_statusBar.SendMessage(WM_SIZE);

    int parts[kStatusPartCount] = { Scale(160), Scale(160 + 140), -1 };
    m_statusBar.SetParts(kStatusPartCount, parts);

    CRect client;
    GetClientRect(&client);
    CRect statusRect;
    m_statusBar.GetWindowRect(&statusRect);

    const int panelHeight = m_toolPanel.PreferredHeight();
    m_toolPanel.MoveWindow(client.left, client.top, client.Width(), panelHeight);

    CRect canvasRect = client;
    canvasRect.top = client.top + panelHeight;
    canvasRect.bottom = (std::max)(canvasRect.top, client.bottom - statusRect.Height());
    m_canvas.MoveWindow(canvasRect);
}

void CMyPaintDlg::SelectTool(ToolId tool)
{
    if (tool != ToolId::Picker)
        m_previousTool = tool;
    else if (m_currentTool != ToolId::Picker)
        m_previousTool = m_currentTool;

    m_currentTool = tool;
    m_canvas.SetTool(m_tools[static_cast<size_t>(tool)].get());
    m_toolPanel.SetCurrentTool(tool);
}

void CMyPaintDlg::OnColorPicked()
{
    m_toolPanel.Invalidate(FALSE);
    SelectTool(m_previousTool); // 그림판처럼 색을 집으면 이전 도구로 돌아간다
}

void CMyPaintDlg::OnInitMenuPopup(CMenu* pPopupMenu, UINT nIndex, BOOL bSysMenu)
{
    CDialog::OnInitMenuPopup(pPopupMenu, nIndex, bSysMenu);
    if (bSysMenu)
        return;

    // 대화 상자에는 ON_UPDATE_COMMAND_UI가 동작하지 않으므로 메뉴를 열 때 직접 갱신한다.
    pPopupMenu->EnableMenuItem(ID_EDIT_UNDO, MF_BYCOMMAND | (m_document.CanUndo() ? MF_ENABLED : MF_GRAYED));
    pPopupMenu->EnableMenuItem(ID_EDIT_REDO, MF_BYCOMMAND | (m_document.CanRedo() ? MF_ENABLED : MF_GRAYED));
    pPopupMenu->CheckMenuItem(ID_IMAGE_TRANSPARENT_BACKGROUND,
                              MF_BYCOMMAND | (m_document.Background().transparent ? MF_CHECKED : MF_UNCHECKED));
}

void CMyPaintDlg::OnImageBackgroundColor()
{
    if (m_canvas.IsStroking())
        return;

    CColorDialog dialog(m_document.Background().color, CC_FULLOPEN | CC_RGBINIT, this);
    dialog.m_cc.lpCustColors = CToolPanel::CustomColors();
    if (dialog.DoModal() != IDOK)
        return;

    CanvasBackground background;
    background.color = dialog.GetColor(); // 색을 고르면 투명 배경은 해제된다
    ApplyBackground(background);
}

void CMyPaintDlg::OnImageTransparentBackground()
{
    if (m_canvas.IsStroking())
        return;

    CanvasBackground background = m_document.Background();
    background.transparent = !background.transparent;
    ApplyBackground(background);
}

void CMyPaintDlg::RunCanvasOperation(const wchar_t* name,
                                     const std::function<ImageProc::Image(const ImageProc::ImageView&)>& operation)
{
    if (m_canvas.IsStroking() || !m_document.Canvas().IsValid())
        return;

    CWaitCursor wait;
    const auto start = std::chrono::steady_clock::now();
    bool ok = false;
    try
    {
        ok = m_document.ReplaceCanvas(operation(m_document.Canvas().View()));
    }
    catch (const std::bad_alloc&)
    {
        ok = false;
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();

    if (!ok)
    {
        ShowError(CString(name) + L": 메모리가 부족해 작업하지 못했습니다.");
        return;
    }

    m_canvas.OnDocumentReset();
    RefreshDocumentView();
    UpdateCanvasSizeStatus();

    CString message;
    message.Format(L"%s: %.1f ms", name, ms);
    ShowStatusMessage(message);
}

void CMyPaintDlg::ShowStatusMessage(const CString& text)
{
    m_statusBar.SetText(text, kStatusMessage, 0);
}

void CMyPaintDlg::OnImageResize()
{
    if (m_canvas.IsStroking() || !m_document.Canvas().IsValid())
        return;

    CResizeDlg dialog(m_document.Canvas().Size(), this);
    if (dialog.DoModal() != IDOK || dialog.ResultSize() == m_document.Canvas().Size())
        return;

    const CSize size = dialog.ResultSize();
    const ImageProc::Interpolation interpolation = dialog.ResultInterpolation();
    RunCanvasOperation(interpolation == ImageProc::Interpolation::Bilinear ? L"크기 조정 (Bilinear)" : L"크기 조정 (Nearest)",
                       [&](const ImageProc::ImageView& src) {
                           return ImageProc::Resize(src, size.cx, size.cy, interpolation);
                       });
}

void CMyPaintDlg::OnImageRotateRight()
{
    RunCanvasOperation(L"오른쪽으로 90° 회전",
                       [](const ImageProc::ImageView& src) { return ImageProc::Rotate90(src, true); });
}

void CMyPaintDlg::OnImageRotateLeft()
{
    RunCanvasOperation(L"왼쪽으로 90° 회전",
                       [](const ImageProc::ImageView& src) { return ImageProc::Rotate90(src, false); });
}

void CMyPaintDlg::OnImageRotate180()
{
    RunCanvasOperation(L"180° 회전", [](const ImageProc::ImageView& src) {
        ImageProc::Image image = ImageProc::Image::CopyOf(src);
        ImageProc::Rotate180(image.View());
        return image;
    });
}

void CMyPaintDlg::OnImageFlipHorizontal()
{
    RunCanvasOperation(L"좌우 대칭", [](const ImageProc::ImageView& src) {
        ImageProc::Image image = ImageProc::Image::CopyOf(src);
        ImageProc::FlipHorizontal(image.View());
        return image;
    });
}

void CMyPaintDlg::OnImageFlipVertical()
{
    RunCanvasOperation(L"상하 대칭", [](const ImageProc::ImageView& src) {
        ImageProc::Image image = ImageProc::Image::CopyOf(src);
        ImageProc::FlipVertical(image.View());
        return image;
    });
}

void CMyPaintDlg::ApplyBackground(const CanvasBackground& background)
{
    if (m_document.SetBackground(background))
        RefreshDocumentView();
}

void CMyPaintDlg::RefreshDocumentView()
{
    m_canvas.Invalidate(FALSE);
    m_toolPanel.SetBackgroundPreview(m_document.Background());
    UpdateTitle();
}

void CMyPaintDlg::OnEditUndo()
{
    if (m_canvas.IsStroking())
        return;
    if (m_document.Undo())
        RefreshDocumentView();
}

void CMyPaintDlg::OnEditRedo()
{
    if (m_canvas.IsStroking())
        return;
    if (m_document.Redo())
        RefreshDocumentView();
}

void CMyPaintDlg::OnCanvasEdited()
{
    UpdateTitle();
}

void CMyPaintDlg::OnSize(UINT nType, int cx, int cy)
{
    CDialog::OnSize(nType, cx, cy);
    if (nType != SIZE_MINIMIZED)
        RecalcLayout();
}

void CMyPaintDlg::OnGetMinMaxInfo(MINMAXINFO* lpMMI)
{
    lpMMI->ptMinTrackSize.x = Scale(kMinWindowWidthDip);
    lpMMI->ptMinTrackSize.y = Scale(kMinWindowHeightDip);
    CDialog::OnGetMinMaxInfo(lpMMI);
}

void CMyPaintDlg::OnClose()
{
    if (ConfirmDiscardChanges())
        EndDialog(IDCANCEL);
}

void CMyPaintDlg::OnAppExit()
{
    SendMessage(WM_CLOSE);
}

void CMyPaintDlg::OnFileNew()
{
    if (!ConfirmDiscardChanges())
        return;

    if (!m_document.New(kDefaultCanvasWidth, kDefaultCanvasHeight))
    {
        ShowError(L"캔버스를 만들지 못했습니다.");
        return;
    }
    OnDocumentReplaced();
}

void CMyPaintDlg::OnFileOpen()
{
    if (!ConfirmDiscardChanges())
        return;

    CFileDialog dialog(TRUE, nullptr, nullptr, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY, ImageIO::OpenFilter(), this);
    if (dialog.DoModal() != IDOK)
        return;

    CString error;
    if (!m_document.Open(dialog.GetPathName(), error))
    {
        ShowError(error);
        return;
    }
    OnDocumentReplaced();
}

void CMyPaintDlg::OnFileSave()
{
    SaveDocument(false);
}

void CMyPaintDlg::OnFileSaveAs()
{
    SaveDocument(true);
}

bool CMyPaintDlg::SaveDocument(bool askPath)
{
    CString path = m_document.Path();

    if (askPath || path.IsEmpty() || !ImageIO::IsSupportedExtension(path))
    {
        CString fileName = m_document.HasPath() ? m_document.DisplayName() : CString(L"제목 없음.png");
        CFileDialog dialog(FALSE, L"png", fileName, OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST,
                           ImageIO::SaveFilter(), this);
        if (dialog.DoModal() != IDOK)
            return false;

        path = dialog.GetPathName();
        if (!ImageIO::IsSupportedExtension(path))
            path += ImageIO::SaveFilterExtension(static_cast<int>(dialog.GetOFN().nFilterIndex));
    }

    CWaitCursor wait;
    CString error;
    if (!m_document.SaveAs(path, error))
    {
        ShowError(error);
        return false;
    }
    UpdateTitle();
    return true;
}

bool CMyPaintDlg::ConfirmDiscardChanges()
{
    if (!m_document.IsModified())
        return true;

    CString message;
    message.Format(L"변경 내용을 '%s'에 저장하시겠습니까?", m_document.DisplayName().GetString());
    switch (MessageBox(message, L"MyPaint", MB_YESNOCANCEL | MB_ICONQUESTION))
    {
    case IDYES:
        return SaveDocument(false);
    case IDNO:
        return true;
    default:
        return false;
    }
}

void CMyPaintDlg::OnDocumentReplaced()
{
    m_canvas.OnDocumentReset();
    RefreshDocumentView();
    UpdateCanvasSizeStatus();
}

void CMyPaintDlg::UpdateTitle()
{
    CString title;
    title.Format(L"%s%s - MyPaint", m_document.IsModified() ? L"*" : L"", m_document.DisplayName().GetString());

    CString current;
    GetWindowText(current);
    if (current != title)
        SetWindowText(title);
}

void CMyPaintDlg::UpdateCursorStatus(bool inside, CPoint canvasPt)
{
    CString text;
    if (inside)
        text.Format(L"%d, %dpx", canvasPt.x, canvasPt.y);
    m_statusBar.SetText(text, kStatusCursor, 0);
}

void CMyPaintDlg::UpdateCanvasSizeStatus()
{
    const CDib& canvas = m_document.Canvas();
    CString text;
    if (canvas.IsValid())
        text.Format(L"%d × %dpx", canvas.Width(), canvas.Height());
    m_statusBar.SetText(text, kStatusCanvasSize, 0);
}

void CMyPaintDlg::ShowError(const CString& message)
{
    MessageBox(message, L"MyPaint", MB_OK | MB_ICONERROR);
}
