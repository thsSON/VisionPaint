#include "pch.h"
#include "MyPaint.h"
#include "MyPaintDlg.h"
#include "ImageProc/FilterRegistry.h"
#include "ImageProc/Geometry.h"
#include "ImageProc/Pipeline.h"
#include "ImageProc/PointFilters.h"
#include "Infra/Logger.h"
#include "Vision/FilterDlg.h"
#include "Vision/FilterSession.h"
#include "Vision/BenchmarkDlg.h"
#include "Vision/PipelineDlg.h"
#include "Vision/VisionSettings.h"
#include "UI/ResizeDlg.h"
#include "Utils/Clipboard.h"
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
        kStatusPixel,
        kStatusCanvasSize,
        kStatusZoom,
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
    ON_COMMAND(ID_IMAGE_CROP, &CMyPaintDlg::OnImageCrop)
    ON_COMMAND(ID_VIEW_ZOOM_IN, &CMyPaintDlg::OnViewZoomIn)
    ON_COMMAND(ID_VIEW_ZOOM_OUT, &CMyPaintDlg::OnViewZoomOut)
    ON_COMMAND(ID_VIEW_ZOOM_100, &CMyPaintDlg::OnViewZoom100)
    ON_COMMAND(ID_VIEW_ZOOM_FIT, &CMyPaintDlg::OnViewZoomFit)
    ON_COMMAND(ID_EDIT_CUT, &CMyPaintDlg::OnEditCut)
    ON_COMMAND(ID_EDIT_COPY, &CMyPaintDlg::OnEditCopy)
    ON_COMMAND(ID_EDIT_PASTE, &CMyPaintDlg::OnEditPaste)
    ON_COMMAND(ID_EDIT_CLEAR, &CMyPaintDlg::OnEditClear)
    ON_COMMAND(ID_EDIT_SELECT_ALL, &CMyPaintDlg::OnEditSelectAll)
    ON_COMMAND(ID_IMAGE_ROTATE_RIGHT, &CMyPaintDlg::OnImageRotateRight)
    ON_COMMAND(ID_IMAGE_ROTATE_LEFT, &CMyPaintDlg::OnImageRotateLeft)
    ON_COMMAND(ID_IMAGE_ROTATE_180, &CMyPaintDlg::OnImageRotate180)
    ON_COMMAND(ID_IMAGE_FLIP_HORIZONTAL, &CMyPaintDlg::OnImageFlipHorizontal)
    ON_COMMAND(ID_IMAGE_FLIP_VERTICAL, &CMyPaintDlg::OnImageFlipVertical)
    ON_COMMAND_RANGE(ID_VISION_FILTER_FIRST, ID_VISION_FILTER_LAST, &CMyPaintDlg::OnVisionFilter)
    ON_COMMAND(ID_VISION_PIPELINE, &CMyPaintDlg::OnVisionPipeline)
    ON_COMMAND(ID_VISION_HISTOGRAM, &CMyPaintDlg::OnVisionHistogram)
    ON_COMMAND(ID_VISION_OPEN_LOG_FOLDER, &CMyPaintDlg::OnVisionOpenLogFolder)
    ON_COMMAND(ID_VISION_MULTITHREAD, &CMyPaintDlg::OnVisionMultithread)
    ON_COMMAND(ID_VISION_BENCHMARK, &CMyPaintDlg::OnVisionBenchmark)
END_MESSAGE_MAP()

CMyPaintDlg::CMyPaintDlg(CWnd* pParent) : CDialog(IDD_MYPAINT_DIALOG, pParent)
{
    // 제목 표시줄(작은 아이콘)과 Alt+Tab(큰 아이콘)에 맞는 크기를 따로 읽는다.
    m_hIcon = static_cast<HICON>(::LoadImage(AfxGetResourceHandle(), MAKEINTRESOURCE(IDR_MAINFRAME), IMAGE_ICON,
                                             ::GetSystemMetrics(SM_CXICON), ::GetSystemMetrics(SM_CYICON), 0));
    m_hSmallIcon = static_cast<HICON>(::LoadImage(AfxGetResourceHandle(), MAKEINTRESOURCE(IDR_MAINFRAME), IMAGE_ICON,
                                                  ::GetSystemMetrics(SM_CXSMICON), ::GetSystemMetrics(SM_CYSMICON), 0));
}

void CMyPaintDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialog::DoDataExchange(pDX);
}

BOOL CMyPaintDlg::OnInitDialog()
{
    CDialog::OnInitDialog();

    SetIcon(m_hIcon, TRUE);
    SetIcon(m_hSmallIcon, FALSE);

    m_hAccel = ::LoadAccelerators(AfxGetResourceHandle(), MAKEINTRESOURCE(IDR_ACCEL));
    Logger::Initialize();
    Logger::Write(Logger::Level::Info, L"App", { L"start" });
    BuildVisionMenu();

    if (!m_document.New(kDefaultCanvasWidth, kDefaultCanvasHeight))
        ShowError(L"캔버스를 만들지 못했습니다.");
    for (int i = 0; i < kToolCount; ++i)
        m_tools[static_cast<size_t>(i)] = CreateTool(static_cast<ToolId>(i));

    m_statusBar.Create(WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, CRect(0, 0, 0, 0), this, IDC_STATUSBAR);

    m_toolPanel.Create(this, IDC_TOOLPANEL);
    m_toolPanel.SetSettings(&m_toolSettings);
    m_toolPanel.onToolSelected = [this](ToolId tool) { SelectTool(tool); };
    m_toolPanel.onEditBackground = [this]() { OnImageBackgroundColor(); };
    m_toolPanel.onHoverText = [this](const CString& text) { ShowStatusMessage(text); };
    m_toolPanel.onSettingsChanged = [this]() { m_canvas.OnToolSettingsChanged(); };
    m_toolPanel.SetBackgroundPreview(m_document.Background());

    m_canvas.Create(this, IDC_CANVAS);
    m_canvas.SetDocument(&m_document);
    m_canvas.SetToolSettings(&m_toolSettings);
    m_canvas.onCursorMoved = [this](bool inside, CPoint pt) { UpdateCursorStatus(inside, pt); };
    m_canvas.onCanvasChanged = [this]() { OnCanvasEdited(); };
    m_canvas.onColorPicked = [this]() { OnColorPicked(); };
    m_canvas.onZoomChanged = [this]() { UpdateZoomStatus(); };
    m_canvas.onCanvasResizing = [this](CSize size) {
        CString text;
        if (size.cx > 0)
            text.Format(L"캔버스 크기: %d × %dpx", size.cx, size.cy);
        ShowStatusMessage(text);
    };
    m_canvas.onCanvasResizeRequested = [this](CSize size) { ResizeCanvasTo(size); };
    m_canvas.onSelectionChanged = [this]() { m_histogramDlg.RequestUpdate(); };

    SelectTool(ToolId::Pencil);

    SetInitialWindowPlacement();
    RecalcLayout();

    // 명령줄로 받은 파일을 연다. (탐색기에서 exe에 그림을 끌어다 놓는 경우 등)
    // 창 크기가 정해진 뒤에 열어야 큰 그림을 창에 맞춰 보여 줄 수 있다.
    if (__argc > 1)
        OpenDocument(__wargv[1]);

    UpdateTitle();
    UpdateCanvasSizeStatus();
    UpdateZoomStatus();

    return TRUE;
}

BOOL CMyPaintDlg::PreTranslateMessage(MSG* pMsg)
{
    // 휠은 포커스가 있는 창으로 가므로, 커서가 캔버스 위에 있으면 캔버스로 보낸다. (스크롤, Ctrl+휠 줌)
    if ((pMsg->message == WM_MOUSEWHEEL || pMsg->message == WM_MOUSEHWHEEL) && pMsg->hwnd != m_canvas.GetSafeHwnd())
    {
        CRect canvasRect;
        m_canvas.GetWindowRect(&canvasRect);
        if (canvasRect.PtInRect(CPoint(GET_X_LPARAM(pMsg->lParam), GET_Y_LPARAM(pMsg->lParam))))
        {
            m_canvas.SendMessage(pMsg->message, pMsg->wParam, pMsg->lParam);
            return TRUE;
        }
    }

    // Esc: 그리는 중이면 지금 획을 취소하고, 선택 영역이 있으면 내려놓고 선택을 해제한다.
    if (pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_ESCAPE)
    {
        if (m_canvas.IsStroking())
        {
            m_canvas.CancelStroke();
            return TRUE;
        }
        if (m_canvas.IsTextEditing() || m_canvas.Selection().IsActive())
        {
            m_canvas.CommitPendingEdits(); // 글 상자는 확정해서 닫는다 (실행 취소로 되돌릴 수 있음)
            return TRUE;
        }
    }

    // 대화 상자는 단축키 테이블을 자동으로 처리하지 않으므로 직접 변환한다.
    // 단, 글 상자에 입력하는 중에는 Ctrl+C/V/Z, Del 등을 글 상자가 받아야 하므로 변환하지 않는다.
    const bool typingText = m_canvas.IsTextEditing() && pMsg->hwnd == m_canvas.TextEditHwnd();
    if (m_hAccel != nullptr && !typingText && pMsg->message >= WM_KEYFIRST && pMsg->message <= WM_KEYLAST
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

    int parts[kStatusPartCount] = { Scale(130), Scale(130 + 260), Scale(130 + 260 + 130), Scale(130 + 260 + 130 + 70), -1 };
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
    // 다른 도구로 바꾸면 떠 있는 선택 영역을 내려놓는다. (그림판과 같은 동작)
    if (tool != ToolId::Select)
        m_canvas.CommitPendingEdits();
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
    const UINT selectionState = MF_BYCOMMAND | (m_canvas.Selection().IsActive() ? MF_ENABLED : MF_GRAYED);
    pPopupMenu->EnableMenuItem(ID_EDIT_CUT, selectionState);
    pPopupMenu->EnableMenuItem(ID_EDIT_COPY, selectionState);
    pPopupMenu->EnableMenuItem(ID_EDIT_CLEAR, selectionState);
    pPopupMenu->EnableMenuItem(ID_IMAGE_CROP, selectionState);
    pPopupMenu->EnableMenuItem(ID_EDIT_PASTE, MF_BYCOMMAND | (Clipboard::HasImage() ? MF_ENABLED : MF_GRAYED));
    pPopupMenu->CheckMenuItem(ID_VISION_MULTITHREAD,
                              MF_BYCOMMAND | (VisionSettings::Multithreading() ? MF_CHECKED : MF_UNCHECKED));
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

    // 선택 영역이 있으면 그 부분에만 적용한다. (그림판과 같은 동작)
    CSelection& selection = m_canvas.Selection();
    const bool onSelection = selection.IsActive();

    CWaitCursor wait;
    const auto start = std::chrono::steady_clock::now();
    bool ok = false;
    try
    {
        if (onSelection)
            ok = selection.Transform(m_document, operation);
        else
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

    CString message;
    if (onSelection)
    {
        m_canvas.NotifySelectionChanged();
        message.Format(L"%s (선택 영역): %.1f ms", name, ms);
    }
    else
    {
        m_canvas.OnDocumentReset();
        RefreshDocumentView();
        UpdateCanvasSizeStatus();
        message.Format(L"%s: %.1f ms", name, ms);
    }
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

    const CSelection& selection = m_canvas.Selection();
    const CSize original = selection.IsActive() ? selection.Rect().Size() : m_document.Canvas().Size();
    CResizeDlg dialog(original, this);
    if (dialog.DoModal() != IDOK || dialog.ResultSize() == original)
        return;

    const CSize size = dialog.ResultSize();
    const ImageProc::Interpolation interpolation = dialog.ResultInterpolation();
    RunCanvasOperation(interpolation == ImageProc::Interpolation::Bilinear ? L"크기 조정 (Bilinear)" : L"크기 조정 (Nearest)",
                       [&](const ImageProc::ImageView& src) {
                           return ImageProc::Resize(src, size.cx, size.cy, interpolation);
                       });
}

void CMyPaintDlg::OnImageCrop()
{
    CSelection& selection = m_canvas.Selection();
    if (m_canvas.IsStroking() || !selection.IsActive())
        return;

    ImageProc::Image content;
    try
    {
        content = selection.Content(m_document);
    }
    catch (const std::bad_alloc&)
    {
        ShowError(L"자르기: 메모리가 부족해 작업하지 못했습니다.");
        return;
    }
    if (!content.IsValid())
        return;

    m_canvas.CommitPendingEdits();
    RunCanvasOperation(L"선택 영역으로 자르기",
                       [&content](const ImageProc::ImageView&) { return std::move(content); });
}

bool CMyPaintDlg::CopySelection()
{
    CSelection& selection = m_canvas.Selection();
    if (!selection.IsActive())
        return false;

    try
    {
        const ImageProc::Image content = selection.Content(m_document);
        if (!Clipboard::CopyImage(m_hWnd, content, m_document.Background().FlattenColor()))
        {
            ShowError(L"클립보드에 복사하지 못했습니다.");
            return false;
        }
        CString message;
        message.Format(L"복사: %d × %dpx", content.Width(), content.Height());
        ShowStatusMessage(message);
        return true;
    }
    catch (const std::bad_alloc&)
    {
        ShowError(L"복사: 메모리가 부족해 작업하지 못했습니다.");
        return false;
    }
}

void CMyPaintDlg::OnEditCopy()
{
    if (!m_canvas.IsStroking())
        CopySelection();
}

void CMyPaintDlg::OnEditCut()
{
    if (!m_canvas.IsStroking() && CopySelection())
        m_canvas.DeleteSelection();
}

void CMyPaintDlg::OnEditClear()
{
    if (!m_canvas.IsStroking())
        m_canvas.DeleteSelection();
}

void CMyPaintDlg::OnEditSelectAll()
{
    if (m_canvas.IsStroking())
        return;
    SelectTool(ToolId::Select);
    m_canvas.SelectAll();
}

void CMyPaintDlg::OnEditPaste()
{
    if (m_canvas.IsStroking())
        return;

    ImageProc::Image image;
    if (!Clipboard::PasteImage(m_hWnd, image))
    {
        ShowError(L"클립보드에 붙여넣을 수 있는 그림이 없습니다.");
        return;
    }

    // 붙여넣는 그림이 캔버스보다 크면 그림판처럼 캔버스를 늘릴지 묻는다.
    m_canvas.CommitPendingEdits();
    const CDib& canvas = m_document.Canvas();
    if (image.Width() > canvas.Width() || image.Height() > canvas.Height())
    {
        const int answer = MessageBox(L"붙여넣는 그림이 캔버스보다 큽니다.\n캔버스를 그림 크기에 맞게 늘릴까요?",
                                      L"MyPaint", MB_YESNOCANCEL | MB_ICONQUESTION);
        if (answer == IDCANCEL)
            return;
        if (answer == IDYES)
        {
            const int width = (std::max)(image.Width(), canvas.Width());
            const int height = (std::max)(image.Height(), canvas.Height());
            RunCanvasOperation(L"캔버스 늘리기", [width, height](const ImageProc::ImageView& src) {
                return ImageProc::ResizeCanvas(src, width, height, ImageProc::kTransparentPixel);
            });
        }
    }

    SelectTool(ToolId::Select);
    m_canvas.PasteFloating(std::move(image), m_canvas.VisibleCanvasTopLeft()); // 보이는 영역 왼쪽 위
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
    m_canvas.CommitPendingEdits();
    if (m_document.SetBackground(background))
        RefreshDocumentView();
}

void CMyPaintDlg::RefreshDocumentView()
{
    m_canvas.Invalidate(FALSE);
    m_histogramDlg.RequestUpdate();
    m_toolPanel.SetBackgroundPreview(m_document.Background());
    UpdateTitle();
}

void CMyPaintDlg::OnEditUndo()
{
    if (m_canvas.IsStroking())
        return;
    m_canvas.CommitPendingEdits(); // 옮기던 선택 영역을 먼저 확정해야 그 이동이 취소된다
    if (m_document.Undo())
        RefreshDocumentView();
}

void CMyPaintDlg::OnEditRedo()
{
    if (m_canvas.IsStroking())
        return;
    m_canvas.CommitPendingEdits();
    if (m_document.Redo())
        RefreshDocumentView();
}

void CMyPaintDlg::OnCanvasEdited()
{
    UpdateTitle();
    m_histogramDlg.RequestUpdate();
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
    OpenDocument(dialog.GetPathName());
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
    m_canvas.CommitPendingEdits(); // 떠 있는 선택 영역도 저장 결과에 포함한다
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
        Logger::Write(Logger::Level::Error, L"Save", { path, error });
        ShowError(error);
        return false;
    }
    CString size;
    size.Format(L"%dx%d", m_document.Canvas().Width(), m_document.Canvas().Height());
    Logger::Write(Logger::Level::Info, L"Save", { path, size, L"OK" });
    UpdateTitle();
    return true;
}

bool CMyPaintDlg::ConfirmDiscardChanges()
{
    m_canvas.CommitPendingEdits();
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
    m_canvas.ResetView(); // 새 문서: 창보다 크면 창에 맞추고, 아니면 100%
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
    CString position;
    CString value;
    if (inside)
    {
        position.Format(L"%d, %dpx", canvasPt.x, canvasPt.y);

        // 픽셀 값: 캔버스에 저장된 값 그대로 (배경과 합성하지 않음). 투명도가 있으면 알파도 보인다.
        const uint32_t p = m_document.Canvas().PixelAt(canvasPt.x, canvasPt.y);
        const unsigned alpha = 255 - (p >> 24);
        if (alpha == 0)
            value = L"투명";
        else if (alpha == 255)
            value.Format(L"R %u  G %u  B %u  Gray %u", (p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF,
                         static_cast<unsigned>(ImageProc::Luma(p)));
        else
            value.Format(L"R %u  G %u  B %u  A %u  Gray %u", (p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF, alpha,
                         static_cast<unsigned>(ImageProc::Luma(p)));
    }
    m_statusBar.SetText(position, kStatusCursor, 0);
    m_statusBar.SetText(value, kStatusPixel, 0);
}

void CMyPaintDlg::UpdateZoomStatus()
{
    CString text;
    text.Format(L"%.0f%%", m_canvas.Zoom() * 100.0);
    m_statusBar.SetText(text, kStatusZoom, 0);
}

void CMyPaintDlg::ResizeCanvasTo(CSize size)
{
    if (static_cast<long long>(size.cx) * size.cy > CDib::kMaxPixels)
    {
        ShowError(L"캔버스가 너무 큽니다.");
        return;
    }
    m_canvas.CommitPendingEdits(); // 선택 영역이 있으면 선택 영역에 적용되므로 먼저 내려놓는다
    // 늘어난 부분은 투명(= 배경이 보임)으로 채운다.
    RunCanvasOperation(L"캔버스 크기 변경", [size](const ImageProc::ImageView& src) {
        return ImageProc::ResizeCanvas(src, size.cx, size.cy, ImageProc::kTransparentPixel);
    });
}

void CMyPaintDlg::OnViewZoomIn()
{
    m_canvas.ZoomIn();
}

void CMyPaintDlg::OnViewZoomOut()
{
    m_canvas.ZoomOut();
}

void CMyPaintDlg::OnViewZoom100()
{
    m_canvas.ZoomTo(1.0);
}

void CMyPaintDlg::OnViewZoomFit()
{
    m_canvas.ZoomToFit();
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

// ---------------------------------------------------------------------------
// 비전 (나만의 기능)
// ---------------------------------------------------------------------------

void CMyPaintDlg::BuildVisionMenu()
{
    CMenu* menuBar = GetMenu();
    if (menuBar == nullptr)
        return;

    CMenu vision;
    vision.CreatePopupMenu();
    std::map<std::wstring, HMENU> submenus; // 분류 이름 → 하위 메뉴
    const std::vector<ImageProc::FilterInfo>& filters = ImageProc::FilterRegistry::Instance().Filters();
    for (size_t i = 0; i < filters.size(); ++i)
    {
        const ImageProc::FilterInfo& info = filters[i];
        const UINT id = ID_VISION_FILTER_FIRST + static_cast<UINT>(i);
        if (id > ID_VISION_FILTER_LAST)
            break;
        // 파라미터가 있는 필터는 대화 상자가 열린다는 뜻으로 "..."을 붙인다.
        const CString text = CString(info.displayName.c_str()) + (info.hasParams ? L"..." : L"");
        if (info.category.empty())
        {
            vision.AppendMenu(MF_STRING, id, text);
            continue;
        }
        auto it = submenus.find(info.category);
        if (it == submenus.end())
        {
            CMenu sub;
            sub.CreatePopupMenu();
            if (vision.GetMenuItemCount() > 0)
                vision.AppendMenu(MF_SEPARATOR);
            vision.AppendMenu(MF_POPUP, reinterpret_cast<UINT_PTR>(sub.m_hMenu), info.category.c_str());
            it = submenus.emplace(info.category, sub.Detach()).first;
        }
        ::AppendMenu(it->second, MF_STRING, id, text);
    }
    vision.AppendMenu(MF_SEPARATOR);
    vision.AppendMenu(MF_STRING, ID_VISION_PIPELINE, L"파이프라인(&P)...\tCtrl+Shift+P");
    vision.AppendMenu(MF_STRING, ID_VISION_HISTOGRAM, L"히스토그램(&H)\tCtrl+H");
    vision.AppendMenu(MF_SEPARATOR);
    CString multithread;
    multithread.Format(L"멀티스레드 사용 (%d 스레드)(&M)", ImageProc::HardwareThreadCount());
    vision.AppendMenu(MF_STRING, ID_VISION_MULTITHREAD, multithread);
    vision.AppendMenu(MF_STRING, ID_VISION_BENCHMARK, L"벤치마크 (단일/멀티 스레드)(&B)...");
    vision.AppendMenu(MF_SEPARATOR);
    vision.AppendMenu(MF_STRING, ID_VISION_OPEN_LOG_FOLDER, L"로그 폴더 열기(&L)");
    menuBar->AppendMenu(MF_POPUP, reinterpret_cast<UINT_PTR>(vision.Detach()), L"비전(&R)");
    DrawMenuBar();
}

void CMyPaintDlg::OnVisionFilter(UINT id)
{
    if (m_canvas.IsStroking() || !m_document.Canvas().IsValid())
        return;
    const std::vector<ImageProc::FilterInfo>& filters = ImageProc::FilterRegistry::Instance().Filters();
    const size_t index = id - ID_VISION_FILTER_FIRST;
    if (index >= filters.size())
        return;
    const ImageProc::FilterInfo& info = filters[index];

    // 글 상자는 확정한다. 선택 영역은 그대로 두고 ROI로 쓴다.
    if (m_canvas.CommitText())
        OnCanvasEdited();

    std::unique_ptr<ImageProc::FilterBase> filter = info.create();
    const auto saved = m_filterParams.find(info.name);
    if (saved != m_filterParams.end())
    {
        for (size_t i = 0; i < saved->second.size() && i < filter->Params().size(); ++i)
            filter->SetValue(i, saved->second[i]);
    }

    CFilterSession session(m_document, m_canvas);
    if (!session.Begin(filter->Margin()))
    {
        ShowError(CString(info.displayName.c_str()) + L": 적용할 영역이 없거나 메모리가 부족합니다.");
        return;
    }

    if (info.hasParams)
    {
        CFilterDlg dialog(*filter, &session, session.TargetText(), this);
        // 이진화: 히스토그램 창에 지금 임계값을 선으로 보여 준다.
        dialog.onPreview = [this](const ImageProc::FilterBase& f) {
            if (const auto* threshold = dynamic_cast<const ImageProc::ThresholdFilter*>(&f))
                m_histogramDlg.SetMarker(threshold->UsedThreshold());
        };
        const INT_PTR result = dialog.DoModal();
        m_histogramDlg.SetMarker(-1);
        if (result != IDOK)
        {
            session.Restore();
            return;
        }
        std::vector<int> values;
        for (size_t i = 0; i < filter->Params().size(); ++i)
            values.push_back(filter->Value(i));
        m_filterParams[info.name] = values;
    }

    // 확정할 때는 미리보기 여부와 관계없이 지금 파라미터로 한 번 더 계산한다. (상태 표시줄의 시간 = 실제 적용 시간)
    ImageProc::FilterBase& f = *filter;
    const CString recipe = CString(CA2W(ImageProc::StepToRecipe(f).c_str(), CP_UTF8));
    const int threads = VisionSettings::Threads();
    double ms = 0;
    try
    {
        CWaitCursor wait;
        ms = session.Apply([&f, threads](const ImageProc::ImageView& src, const ImageProc::ImageView& dst,
                                         const ImageProc::Rect& roi) { ImageProc::ApplyFilter(f, src, dst, roi, threads); });
    }
    catch (const std::bad_alloc&)
    {
        session.Restore();
        Logger::Write(Logger::Level::Error, L"Filter", { recipe, session.LogTarget(), L"out of memory" });
        ShowError(CString(info.displayName.c_str()) + L": 메모리가 부족해 작업하지 못했습니다.");
        return;
    }
    if (session.Commit())
        OnCanvasEdited();

    const CString autoInfo = CString(CA2W(filter->AutoInfo().c_str(), CP_UTF8));
    CString time;
    time.Format(L"%.1f ms", ms);
    Logger::Write(Logger::Level::Info, L"Filter",
                  { autoInfo.IsEmpty() ? recipe : recipe + L"(" + autoInfo + L")", session.LogTarget(),
                    VisionSettings::ThreadsText(session.TargetSize()), time, L"OK" });

    CString message;
    message.Format(L"%s (%s): %s", info.displayName.c_str(), session.TargetText().GetString(), time.GetString());
    if (!autoInfo.IsEmpty())
        message += L" · " + autoInfo;
    ShowStatusMessage(message);
}

void CMyPaintDlg::OnVisionPipeline()
{
    if (m_canvas.IsStroking() || !m_document.Canvas().IsValid())
        return;
    if (m_canvas.CommitText())
        OnCanvasEdited();

    CFilterSession session(m_document, m_canvas);
    // 단계는 대화 상자에서 바뀌므로 등록된 필터 중 가장 큰 이웃 범위만큼 원본을 확보한다.
    if (!session.Begin(ImageProc::FilterRegistry::Instance().MaxMargin()))
    {
        ShowError(L"파이프라인: 적용할 영역이 없거나 메모리가 부족합니다.");
        return;
    }
    CPipelineDlg dialog(session, this);
    if (dialog.DoModal() != IDOK || dialog.Pipeline().Empty())
    {
        session.Restore();
        return;
    }

    ImageProc::Pipeline& pipeline = dialog.Pipeline();
    std::vector<ImageProc::Pipeline::StepResult> results;
    const int threads = VisionSettings::Threads();
    double ms = 0;
    try
    {
        CWaitCursor wait;
        ms = session.Apply([&](const ImageProc::ImageView& src, const ImageProc::ImageView& dst,
                               const ImageProc::Rect& roi) { results = pipeline.Run(src, dst, roi, threads); });
    }
    catch (const std::bad_alloc&)
    {
        session.Restore();
        Logger::Write(Logger::Level::Error, L"Pipeline",
                      { CString(CA2W(pipeline.ToRecipe().c_str(), CP_UTF8)), session.LogTarget(), L"out of memory" });
        ShowError(L"파이프라인: 메모리가 부족해 작업하지 못했습니다.");
        return;
    }
    // 파이프라인 전체가 실행 취소 한 단계
    if (session.Commit())
        OnCanvasEdited();

    CString time;
    time.Format(L"%.1f ms", ms);
    Logger::Write(Logger::Level::Info, L"Pipeline",
                  { CString(CA2W(pipeline.Describe(results).c_str(), CP_UTF8)), session.LogTarget(),
                    VisionSettings::ThreadsText(session.TargetSize()), time, L"OK" });

    CString message;
    message.Format(L"파이프라인 %zu단계 (%s): %s", pipeline.Steps().size(), session.TargetText().GetString(),
                   time.GetString());
    for (const auto& r : results)
    {
        if (!r.autoInfo.empty())
            message += L" · " + CString(CA2W(r.autoInfo.c_str(), CP_UTF8));
    }
    ShowStatusMessage(message);
}

void CMyPaintDlg::OnVisionHistogram()
{
    if (m_histogramDlg.GetSafeHwnd() == nullptr)
    {
        // 선택 영역이 있으면 그 영역(ROI), 떠 있는 선택 영역이면 그 이미지
        m_histogramDlg.Create(this, [this](ImageProc::ImageView& view, ImageProc::Rect& roi, CString& target) {
            if (!m_document.Canvas().IsValid())
                return false;
            CSelection& selection = m_canvas.Selection();
            if (selection.IsFloating())
            {
                view = selection.FloatingView();
                roi = ImageProc::Rect{ 0, 0, view.width, view.height };
                target.Format(L"선택 영역 %d × %dpx", view.width, view.height);
                return true;
            }
            view = m_document.Canvas().View();
            CRect r = m_document.Canvas().Bounds();
            if (selection.IsActive() && r.IntersectRect(&selection.Rect(), m_document.Canvas().Bounds()))
                target.Format(L"선택 영역 %d × %dpx", r.Width(), r.Height());
            else
                target.Format(L"전체 %d × %dpx", r.Width(), r.Height());
            roi = ImageProc::Rect{ r.left, r.top, r.Width(), r.Height() };
            return true;
        });
    }
    m_histogramDlg.ShowAndUpdate();
}

void CMyPaintDlg::OnVisionMultithread()
{
    VisionSettings::SetMultithreading(!VisionSettings::Multithreading());
    CString message;
    if (VisionSettings::Multithreading())
        message.Format(L"멀티스레드 처리: 켜짐 (%d 스레드)", ImageProc::HardwareThreadCount());
    else
        message = L"멀티스레드 처리: 꺼짐 (단일 스레드)";
    ShowStatusMessage(message);
}

void CMyPaintDlg::OnVisionBenchmark()
{
    if (m_canvas.IsStroking() || !m_document.Canvas().IsValid())
        return;
    if (m_canvas.CommitText())
        OnCanvasEdited();

    // 캔버스를 바꾸지 않도록 사본으로 잰다. 선택 영역이 있으면 그 부분.
    ImageProc::Image image;
    CString target;
    try
    {
        CSelection& selection = m_canvas.Selection();
        if (selection.IsActive())
        {
            image = selection.Content(m_document);
            target.Format(L"%d × %dpx, 선택 영역", image.Width(), image.Height());
        }
        else
        {
            image = ImageProc::Image::CopyOf(m_document.Canvas().View());
            target.Format(L"%d × %dpx", image.Width(), image.Height());
        }
    }
    catch (const std::bad_alloc&)
    {
        ShowError(L"벤치마크: 메모리가 부족합니다.");
        return;
    }
    if (!image.IsValid())
        return;
    CBenchmarkDlg dialog(std::move(image), target, this);
    dialog.DoModal();
}

void CMyPaintDlg::OnVisionOpenLogFolder()
{
    const CString folder = Logger::Folder();
    if (folder.IsEmpty())
    {
        ShowError(L"로그 폴더를 만들 수 없어 로그를 기록하지 않고 있습니다.");
        return;
    }
    ::ShellExecuteW(m_hWnd, L"open", folder, nullptr, nullptr, SW_SHOWNORMAL);
}

bool CMyPaintDlg::OpenDocument(const CString& path)
{
    CString error;
    CWaitCursor wait;
    if (!m_document.Open(path, error))
    {
        Logger::Write(Logger::Level::Error, L"Open", { path, error });
        ShowError(error);
        return false;
    }
    CString size;
    size.Format(L"%dx%d", m_document.Canvas().Width(), m_document.Canvas().Height());
    Logger::Write(Logger::Level::Info, L"Open", { path, size, L"OK" });
    OnDocumentReplaced();
    return true;
}
