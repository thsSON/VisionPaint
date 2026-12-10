#include "pch.h"
#include "UI/CanvasView.h"
#include "Core/PaintDocument.h"
#include "Utils/TextRenderer.h"
#include "Resource.h"

#include <cmath>
#include <iterator>
#include <map>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    const COLORREF kWorkspaceColor = RGB(203, 213, 228);
    const COLORREF kHandleBorder = RGB(85, 85, 85);
    constexpr int kCheckerDip = 8;     // 투명 배경 격자 한 칸 크기 (화면 기준이라 줌과 무관)
    constexpr int kHandleDip = 6;      // 캔버스 크기 조절 손잡이 크기
    constexpr int kScrollLineDip = 40; // 스크롤 화살표/휠 한 칸
    constexpr uint32_t kCheckerLight = 0xFFFFFF;
    constexpr uint32_t kCheckerDark = 0xD9D9D9;

    constexpr double kMinZoom = 0.02;
    constexpr double kMaxZoom = 16.0;
    // 휠 한 칸(WHEEL_DELTA)에 곱하는 배율. 현재 배율에 곱하므로 확대할수록 변화량도 커진다.
    constexpr double kZoomStep = 1.1;
    // 키보드(Ctrl + +/-)와 메뉴의 확대/축소 단계. 휠로 kMinZoom까지 줄인 상태에서도 축소가 되도록 12.5% 아래도 둔다.
    constexpr double kZoomLevels[] = { 0.02, 0.03, 0.05, 0.08, 0.125, 0.25, 0.5, 0.75,
                                       1.0,  2.0,  3.0,  4.0,  6.0,   8.0,  12.0, 16.0 };
    constexpr int kMaxCanvasDimension = 30000;
    constexpr UINT kTextEditId = 100;

    bool IsShiftDown()
    {
        return (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
    }

    int FloorDiv(double value, double zoom)
    {
        return static_cast<int>(std::floor(value / zoom));
    }

    int CeilMul(int value, double zoom)
    {
        return static_cast<int>(std::ceil(value * zoom - 1e-9));
    }

    // 휠 입력량(zDelta)만큼 배율을 바꾼다. 한 칸(120)이면 1.1배, 정밀 휠·터치패드의 작은 값은 그만큼 조금,
    // 빠르게 굴려 한 번에 여러 칸이 오면 1.1^칸 수. 지수로 계산하므로 같은 양을 되돌리면 원래 배율로 돌아온다.
    double ScaleZoom(double zoom, double notches)
    {
        double scaled = zoom * std::pow(kZoomStep, notches);
        if (std::abs(scaled - 1.0) < 1e-6) // 1.1^n · 1.1^-n의 부동소수 오차로 100%가 99.99…%가 되지 않게
            scaled = 1.0;
        return scaled;
    }

    // 현재 배율보다 큰(작은) 첫 단계. 휠이나 '창에 맞추기'로 137%처럼 표에 없는 배율이어도 다음 단계로 간다.
    // 비교는 상대 오차로 해서, 계산 오차로 표의 값과 거의 같은 배율(예: 0.99999999)에서 같은 값에 걸리지 않게 한다.
    double NextZoomLevel(double zoom)
    {
        for (const double level : kZoomLevels)
        {
            if (level > zoom * (1.0 + 1e-6))
                return level;
        }
        return zoom; // 이미 최대
    }

    double PreviousZoomLevel(double zoom)
    {
        for (auto it = std::rbegin(kZoomLevels); it != std::rend(kZoomLevels); ++it)
        {
            if (*it < zoom * (1.0 - 1e-6))
                return *it;
        }
        return zoom; // 이미 최소
    }

    // 가운데가 빈 십자 커서 (res/Crosshair.cur). 상태 표시줄의 픽셀 값을 보며 맞출 때 그 픽셀이 가려지지 않는다.
    // 모니터 DPI에 맞는 시스템 커서 크기로 불러 크기별로 보관한다. (LR_SHARED는 크기를 지정할 때 쓸 수 없다)
    HCURSOR CanvasCrossCursor(UINT dpi)
    {
        struct Cache
        {
            std::map<int, HCURSOR> cursors;
            ~Cache()
            {
                for (auto& entry : cursors)
                    ::DestroyCursor(entry.second);
            }
        };
        static Cache cache;

        const int size = ::GetSystemMetricsForDpi(SM_CXCURSOR, dpi);
        auto it = cache.cursors.find(size);
        if (it == cache.cursors.end())
        {
            HCURSOR cursor = static_cast<HCURSOR>(::LoadImage(AfxGetResourceHandle(), MAKEINTRESOURCE(IDC_CANVAS_CROSS),
                                                              IMAGE_CURSOR, size, size, LR_DEFAULTCOLOR));
            if (cursor == nullptr)
                return ::LoadCursor(nullptr, IDC_CROSS);
            it = cache.cursors.emplace(size, cursor).first;
        }
        return it->second;
    }

    void DrawDottedRect(CDC& dc, const CRect& rect)
    {
        // 흰 바탕의 검은 점선: 어떤 그림 위에서도 보인다.
        CPen pen(PS_DOT, 1, RGB(0, 0, 0));
        CPen* oldPen = dc.SelectObject(&pen);
        CGdiObject* oldBrush = dc.SelectStockObject(NULL_BRUSH);
        const int oldMode = dc.SetBkMode(OPAQUE);
        const COLORREF oldBk = dc.SetBkColor(RGB(255, 255, 255));
        dc.Rectangle(rect);
        dc.SetBkColor(oldBk);
        dc.SetBkMode(oldMode);
        dc.SelectObject(oldBrush);
        dc.SelectObject(oldPen);
    }
}

BEGIN_MESSAGE_MAP(CCanvasView, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_SIZE()
    ON_WM_HSCROLL()
    ON_WM_VSCROLL()
    ON_WM_MOUSEWHEEL()
    ON_WM_MOUSEHWHEEL()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
    ON_WM_RBUTTONDOWN()
    ON_WM_RBUTTONUP()
    ON_WM_MOUSEMOVE()
    ON_WM_MOUSELEAVE()
    ON_WM_SETCURSOR()
    ON_WM_CAPTURECHANGED()
    ON_EN_CHANGE(kTextEditId, &CCanvasView::OnTextChanged)
    ON_WM_CTLCOLOR()
END_MESSAGE_MAP()

BOOL CCanvasView::Create(CWnd* parent, UINT id)
{
    const CString className = AfxRegisterWndClass(0, ::LoadCursor(nullptr, IDC_ARROW), nullptr, nullptr);
    return CWnd::CreateEx(0, className, nullptr, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_HSCROLL | WS_VSCROLL,
                          CRect(0, 0, 0, 0), parent, id);
}

void CCanvasView::SetTool(ITool* tool)
{
    CancelStroke();
    CommitText();
    m_tool = tool;
}

void CCanvasView::OnDocumentReset()
{
    if (m_stroking)
    {
        m_stroking = false;
        m_strokeDirty.SetRectEmpty();
        ReleaseStrokeCapture();
    }
    m_selection.Reset(); // 문서가 바뀌었으므로 기록 없이 버린다
    m_drawnSelection.SetRectEmpty();
    DestroyTextEdit();
    UpdateScrollBars();
    Invalidate(FALSE);
}

void CCanvasView::ResetView()
{
    OnDocumentReset();
    m_scroll = CPoint(0, 0);

    CRect client;
    GetClientRect(&client);
    const CSize size = HasCanvas() ? m_document->Canvas().Size() : CSize(0, 0);
    const bool fits = client.IsRectEmpty()
        || (size.cx + 2 * Margin() <= client.Width() && size.cy + 2 * Margin() <= client.Height());
    if (fits)
    {
        m_zoom = 1.0;
        UpdateScrollBars();
        Invalidate(FALSE);
        if (onZoomChanged)
            onZoomChanged();
    }
    else
    {
        ZoomToFit();
    }
}

bool CCanvasView::HasCanvas() const
{
    return m_document != nullptr && m_document->Canvas().IsValid();
}

int CCanvasView::Scale(int dip) const
{
    return ::MulDiv(dip, static_cast<int>(::GetDpiForWindow(m_hWnd)), 96);
}

// ---------------------------------------------------------------------------
// 좌표 변환
//   클라이언트 = 원점 + 캔버스 × 줌, 원점 = 여백 − 스크롤
//   캔버스 픽셀 x는 클라이언트 [원점 + ceil(x·줌), 원점 + ceil((x+1)·줌)) 범위에 보인다.
// ---------------------------------------------------------------------------

CPoint CCanvasView::CanvasOrigin() const
{
    const int margin = Margin();
    return CPoint(margin - m_scroll.x, margin - m_scroll.y);
}

CPoint CCanvasView::ClientToCanvas(CPoint pt) const
{
    const CPoint origin = CanvasOrigin();
    return CPoint(FloorDiv(pt.x - origin.x, m_zoom), FloorDiv(pt.y - origin.y, m_zoom));
}

CRect CCanvasView::CanvasToClient(const CRect& rect) const
{
    const CPoint origin = CanvasOrigin();
    return CRect(origin.x + CeilMul(rect.left, m_zoom), origin.y + CeilMul(rect.top, m_zoom),
                 origin.x + CeilMul(rect.right, m_zoom), origin.y + CeilMul(rect.bottom, m_zoom));
}

CRect CCanvasView::CanvasRectInClient() const
{
    if (!HasCanvas())
        return CRect();
    return CanvasToClient(m_document->Canvas().Bounds());
}

CPoint CCanvasView::VisibleCanvasTopLeft() const
{
    const CPoint pt = ClientToCanvas(CPoint(0, 0));
    return CPoint((std::max)(0L, pt.x), (std::max)(0L, pt.y));
}

// ---------------------------------------------------------------------------
// 스크롤과 줌
// ---------------------------------------------------------------------------

CSize CCanvasView::ContentSize() const
{
    if (!HasCanvas())
        return CSize(0, 0);
    const CSize size = m_document->Canvas().Size();
    const int margin = Margin();
    return CSize(CeilMul(size.cx, m_zoom) + 2 * margin, CeilMul(size.cy, m_zoom) + 2 * margin);
}

void CCanvasView::UpdateScrollBars()
{
    if (m_updatingScroll || GetSafeHwnd() == nullptr)
        return;
    m_updatingScroll = true;

    // 스크롤바가 나타나거나 사라지면 클라이언트 크기가 바뀌므로 두 번 계산한다.
    for (int pass = 0; pass < 2; ++pass)
    {
        CRect client;
        GetClientRect(&client);
        const CSize content = ContentSize();

        m_scroll.x = (std::max)(0L, (std::min)(m_scroll.x, content.cx - client.Width()));
        m_scroll.y = (std::max)(0L, (std::min)(m_scroll.y, content.cy - client.Height()));

        SCROLLINFO si{ sizeof(SCROLLINFO), SIF_RANGE | SIF_PAGE | SIF_POS };
        si.nMin = 0;
        si.nMax = static_cast<int>((std::max)(0L, content.cx - 1));
        si.nPage = static_cast<UINT>(client.Width());
        si.nPos = m_scroll.x;
        SetScrollInfo(SB_HORZ, &si, TRUE);

        si.nMax = static_cast<int>((std::max)(0L, content.cy - 1));
        si.nPage = static_cast<UINT>(client.Height());
        si.nPos = m_scroll.y;
        SetScrollInfo(SB_VERT, &si, TRUE);
    }
    m_updatingScroll = false;
}

void CCanvasView::ScrollTo(CPoint position)
{
    CRect client;
    GetClientRect(&client);
    const CSize content = ContentSize();
    position.x = (std::max)(0L, (std::min)(position.x, content.cx - client.Width()));
    position.y = (std::max)(0L, (std::min)(position.y, content.cy - client.Height()));
    if (position == m_scroll)
        return;

    CommitText(); // 글 상자는 화면에 붙어 있으므로 스크롤 전에 확정한다
    m_scroll = position;
    SetScrollPos(SB_HORZ, m_scroll.x, TRUE);
    SetScrollPos(SB_VERT, m_scroll.y, TRUE);
    Invalidate(FALSE);
}

void CCanvasView::ScrollBy(int dx, int dy)
{
    ScrollTo(CPoint(m_scroll.x + dx, m_scroll.y + dy));
}

void CCanvasView::SetZoomAround(double zoom, CPoint anchor)
{
    zoom = (std::max)(kMinZoom, (std::min)(kMaxZoom, zoom));
    if (std::abs(zoom - m_zoom) < 1e-9)
        return;
    CommitText();

    // anchor 아래의 캔버스 지점(실수)이 줌 뒤에도 anchor에 오도록 스크롤을 정한다.
    const CPoint origin = CanvasOrigin();
    const double canvasX = (anchor.x - origin.x) / m_zoom;
    const double canvasY = (anchor.y - origin.y) / m_zoom;
    m_zoom = zoom;
    const int margin = Margin();
    m_scroll = CPoint(static_cast<int>(std::lround(margin + canvasX * zoom - anchor.x)),
                      static_cast<int>(std::lround(margin + canvasY * zoom - anchor.y)));

    UpdateScrollBars();
    m_drawnSelection.SetRectEmpty();
    Invalidate(FALSE);
    if (onZoomChanged)
        onZoomChanged();
}

void CCanvasView::ZoomTo(double zoom)
{
    CRect client;
    GetClientRect(&client);
    SetZoomAround(zoom, client.CenterPoint());
}

void CCanvasView::ZoomIn()
{
    ZoomTo(NextZoomLevel(m_zoom));
}

void CCanvasView::ZoomOut()
{
    ZoomTo(PreviousZoomLevel(m_zoom));
}

void CCanvasView::ZoomToFit()
{
    if (!HasCanvas())
        return;
    CommitText();

    // 스크롤바가 없어진 상태의 크기를 기준으로 계산한다.
    CRect window;
    GetWindowRect(&window);
    const CSize size = m_document->Canvas().Size();
    const int margin = Margin();
    // 반올림으로 1px 넘쳐 스크롤바가 다시 생기지 않도록 1px 여유를 둔다.
    const double zx = static_cast<double>(window.Width() - 2 * margin - 1) / size.cx;
    const double zy = static_cast<double>(window.Height() - 2 * margin - 1) / size.cy;

    m_scroll = CPoint(0, 0);
    m_zoom = (std::max)(kMinZoom, (std::min)(kMaxZoom, (std::min)(zx, zy)));
    UpdateScrollBars();
    m_drawnSelection.SetRectEmpty();
    Invalidate(FALSE);
    if (onZoomChanged)
        onZoomChanged();
}

void CCanvasView::OnSize(UINT nType, int cx, int cy)
{
    CWnd::OnSize(nType, cx, cy);
    UpdateScrollBars();
    Invalidate(FALSE);
}

void CCanvasView::OnHScroll(UINT nSBCode, UINT /*nPos*/, CScrollBar* /*pScrollBar*/)
{
    SCROLLINFO si{ sizeof(SCROLLINFO), SIF_ALL };
    GetScrollInfo(SB_HORZ, &si);
    const int line = Scale(kScrollLineDip);
    switch (nSBCode)
    {
    case SB_LINELEFT:      ScrollBy(-line, 0); break;
    case SB_LINERIGHT:     ScrollBy(line, 0); break;
    case SB_PAGELEFT:      ScrollBy(-static_cast<int>(si.nPage), 0); break;
    case SB_PAGERIGHT:     ScrollBy(static_cast<int>(si.nPage), 0); break;
    case SB_LEFT:          ScrollTo(CPoint(0, m_scroll.y)); break;
    case SB_RIGHT:         ScrollTo(CPoint(si.nMax, m_scroll.y)); break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION: ScrollTo(CPoint(si.nTrackPos, m_scroll.y)); break; // nPos는 16비트라 쓰지 않는다
    default: break;
    }
}

void CCanvasView::OnVScroll(UINT nSBCode, UINT /*nPos*/, CScrollBar* /*pScrollBar*/)
{
    SCROLLINFO si{ sizeof(SCROLLINFO), SIF_ALL };
    GetScrollInfo(SB_VERT, &si);
    const int line = Scale(kScrollLineDip);
    switch (nSBCode)
    {
    case SB_LINEUP:        ScrollBy(0, -line); break;
    case SB_LINEDOWN:      ScrollBy(0, line); break;
    case SB_PAGEUP:        ScrollBy(0, -static_cast<int>(si.nPage)); break;
    case SB_PAGEDOWN:      ScrollBy(0, static_cast<int>(si.nPage)); break;
    case SB_TOP:           ScrollTo(CPoint(m_scroll.x, 0)); break;
    case SB_BOTTOM:        ScrollTo(CPoint(m_scroll.x, si.nMax)); break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION: ScrollTo(CPoint(m_scroll.x, si.nTrackPos)); break;
    default: break;
    }
}

BOOL CCanvasView::OnMouseWheel(UINT nFlags, short zDelta, CPoint pt)
{
    // Ctrl + 휠: 커서 위치 기준 확대/축소, Shift + 휠: 가로 스크롤, 휠: 세로 스크롤
    if (nFlags & MK_CONTROL)
    {
        ScreenToClient(&pt);
        SetZoomAround(ScaleZoom(m_zoom, static_cast<double>(zDelta) / WHEEL_DELTA), pt);
        return TRUE;
    }

    const int amount = ::MulDiv(-zDelta, Scale(kScrollLineDip) * 3, WHEEL_DELTA);
    if (nFlags & MK_SHIFT)
        ScrollBy(amount, 0);
    else
        ScrollBy(0, amount);
    return TRUE;
}

void CCanvasView::OnMouseHWheel(UINT /*nFlags*/, short zDelta, CPoint /*pt*/)
{
    ScrollBy(::MulDiv(zDelta, Scale(kScrollLineDip) * 3, WHEEL_DELTA), 0);
}

// ---------------------------------------------------------------------------
// 도구와 선택 영역
// ---------------------------------------------------------------------------

ToolContext CCanvasView::MakeContext()
{
    return ToolContext{
        *m_document,
        *m_settings,
        m_strokeButton,
        IsShiftDown(),
        [this](const CRect& r) {
            m_strokeDirty.UnionRect(&m_strokeDirty, &r); // 빈 사각형은 UnionRect가 무시한다
            InvalidateCanvasRect(r);
        },
        [this](const CRect& r) {
            m_document->RestoreFromShadow(r);
            // 되돌린 영역이 지금까지 바뀐 영역을 모두 덮으면, 남은 변경이 없다.
            CRect combined;
            combined.UnionRect(&r, &m_strokeDirty);
            if (combined == r)
                m_strokeDirty.SetRectEmpty();
            InvalidateCanvasRect(r);
        },
        [this]() {
            if (onColorPicked)
                onColorPicked();
        },
        m_selection,
        [this]() { NotifySelectionChanged(); },
        [this]() {
            if (onCanvasChanged)
                onCanvasChanged();
        },
        [this]() { return CommitText(); },
        [this](const CRect& box) { BeginText(box); },
        [this](const CRect& r) { SetPreviewFrame(r); },
        m_strokeDragged,
    };
}

void CCanvasView::TrackStrokeDrag(CPoint clientPt)
{
    if (m_strokeDragged)
        return;
    m_strokeDragged = std::abs(clientPt.x - m_strokeStart.x) >= ::GetSystemMetrics(SM_CXDRAG) ||
                      std::abs(clientPt.y - m_strokeStart.y) >= ::GetSystemMetrics(SM_CYDRAG);
}

void CCanvasView::SetPreviewFrame(const CRect& canvasRect)
{
    if (canvasRect == m_previewFrame)
        return;
    // 이전 테두리와 새 테두리 자리를 모두 다시 그린다.
    InvalidateCanvasRect(m_previewFrame);
    m_previewFrame = canvasRect;
    InvalidateCanvasRect(m_previewFrame);
}

void CCanvasView::NotifySelectionChanged()
{
    const CRect now = m_selection.Rect();
    CRect dirty;
    dirty.UnionRect(&m_drawnSelection, &now);
    m_drawnSelection = now;
    if (!dirty.IsRectEmpty())
        InvalidateCanvasRect(dirty);
    if (onSelectionChanged)
        onSelectionChanged();
}

bool CCanvasView::CommitSelection()
{
    if (!m_selection.IsActive() || m_document == nullptr)
        return false;
    const bool changed = m_selection.Drop(*m_document);
    NotifySelectionChanged();
    if (changed && onCanvasChanged)
        onCanvasChanged();
    return changed;
}

bool CCanvasView::CommitPendingEdits()
{
    const bool text = CommitText();
    const bool selection = CommitSelection();
    return text || selection;
}

// ---------------------------------------------------------------------------
// 글 상자 (텍스트 도구)
// ---------------------------------------------------------------------------

void CCanvasView::BeginText(const CRect& canvasBox)
{
    CommitText();
    if (!HasCanvas() || m_settings == nullptr)
        return;

    m_textBox = canvasBox;
    const DWORD style = WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | ES_NOHIDESEL;
    if (!m_textEdit.Create(style, CRect(0, 0, 0, 0), this, kTextEditId))
        return;
    LayoutTextEdit();
    m_textEdit.SetFocus();
}

void CCanvasView::LayoutTextEdit()
{
    if (!IsTextEditing())
        return;

    // 내용에 맞춰 높이를 늘린다. (너비는 상자 너비로 고정하고 줄을 바꾼다)
    CString text;
    m_textEdit.GetWindowText(text);
    m_textBox.bottom = m_textBox.top
        + (std::max)(m_textBox.Height(), TextRenderer::MeasureHeight(m_textBox.Width(), text, m_settings->font));

    // 화면 글꼴은 줌을 곱한 크기로 만들어, 확정했을 때와 같은 모양이 되게 한다.
    LOGFONT lf = m_settings->font;
    lf.lfHeight = static_cast<LONG>(std::lround(lf.lfHeight * m_zoom));
    lf.lfQuality = ANTIALIASED_QUALITY;
    m_textFont.DeleteObject();
    m_textFont.CreateFontIndirect(&lf);
    m_textEdit.SetFont(&m_textFont, FALSE);
    m_textEdit.SetMargins(0, 0);

    const CRect client = CanvasToClient(m_textBox);
    m_textEdit.MoveWindow(client);
    Invalidate(FALSE); // 글 상자 테두리
}

void CCanvasView::DestroyTextEdit()
{
    if (IsTextEditing())
    {
        m_textEdit.DestroyWindow();
        Invalidate(FALSE);
    }
}

bool CCanvasView::CommitText()
{
    if (!IsTextEditing())
        return false;

    CString text;
    m_textEdit.GetWindowText(text);
    text.Replace(L"\r\n", L"\n");
    const CRect box = m_textBox;
    DestroyTextEdit();

    if (text.IsEmpty() || !HasCanvas())
        return true;

    const CRect changed = TextRenderer::Render(m_document->Canvas(), box, text, m_settings->font,
                                               m_settings->primaryColor);
    InvalidateCanvasRect(box);
    if (m_document->CommitEdit(changed) && onCanvasChanged)
        onCanvasChanged();
    return true;
}

void CCanvasView::OnToolSettingsChanged()
{
    if (IsTextEditing())
    {
        LayoutTextEdit();
        m_textEdit.Invalidate();
    }
}

void CCanvasView::OnTextChanged()
{
    LayoutTextEdit();
}

HBRUSH CCanvasView::OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor)
{
    if (pWnd != nullptr && pWnd->GetSafeHwnd() == m_textEdit.GetSafeHwnd() && m_settings != nullptr)
    {
        // 입력하는 동안에도 확정될 색으로 보이게 한다.
        if (m_textBackground.GetSafeHandle() == nullptr)
            m_textBackground.CreateSolidBrush(RGB(255, 255, 255));
        pDC->SetTextColor(m_settings->primaryColor);
        pDC->SetBkColor(RGB(255, 255, 255));
        return static_cast<HBRUSH>(m_textBackground.GetSafeHandle());
    }
    return CWnd::OnCtlColor(pDC, pWnd, nCtlColor);
}

bool CCanvasView::DeleteSelection()
{
    if (!m_selection.IsActive() || m_document == nullptr)
        return false;
    const CRect area = m_selection.Rect();
    const bool changed = m_selection.Delete(*m_document);
    InvalidateCanvasRect(area);
    NotifySelectionChanged();
    if (changed && onCanvasChanged)
        onCanvasChanged();
    return changed;
}

void CCanvasView::SelectAll()
{
    if (!HasCanvas())
        return;
    CommitSelection();
    m_selection.SetRect(m_document->Canvas().Bounds());
    NotifySelectionChanged();
}

void CCanvasView::PasteFloating(ImageProc::Image&& image, CPoint topLeft)
{
    CommitSelection();
    m_selection.SetFloating(std::move(image), topLeft);
    NotifySelectionChanged();
}

void CCanvasView::InvalidateCanvasRect(const CRect& canvasRect)
{
    // 선택 테두리와 크기 조절 손잡이가 캔버스 바깥 몇 픽셀에 걸치므로 넉넉히 다시 그린다.
    CRect r = CanvasToClient(canvasRect);
    r.InflateRect(2, 2);
    InvalidateRect(&r, FALSE);
}

// ---------------------------------------------------------------------------
// 그리기
// ---------------------------------------------------------------------------

void CCanvasView::OnPaint()
{
    CPaintDC dc(this);

    CRect client;
    GetClientRect(&client);
    if (client.IsRectEmpty())
        return;

    // 더블 버퍼링: 메모리 DC에 모두 그린 뒤 한 번에 화면으로 복사한다.
    CDC memDC;
    memDC.CreateCompatibleDC(&dc);
    CBitmap buffer;
    buffer.CreateCompatibleBitmap(&dc, client.Width(), client.Height());
    CBitmap* oldBitmap = memDC.SelectObject(&buffer);

    memDC.FillSolidRect(client, kWorkspaceColor);

    // 다시 그려야 하는 부분만 합성한다. (그리는 중에는 붓 주변 작은 영역만 갱신된다)
    CRect visible;
    if (HasCanvas() && visible.IntersectRect(CanvasRectInClient(), &dc.m_ps.rcPaint))
        DrawCanvas(memDC, visible);
    if (HasCanvas())
    {
        DrawResizeHandles(memDC);
        DrawSelectionFrame(memDC);
        if (!m_previewFrame.IsRectEmpty())
        {
            CRect frame = CanvasToClient(m_previewFrame);
            frame.InflateRect(1, 1);
            DrawDottedRect(memDC, frame);
        }
        if (IsTextEditing())
        {
            CRect frame = CanvasToClient(m_textBox);
            frame.InflateRect(1, 1);
            DrawDottedRect(memDC, frame);
        }
        if (m_resizeHandle != Handle::None)
        {
            CRect preview = CanvasToClient(CRect(CPoint(0, 0), m_resizePreview));
            preview.InflateRect(0, 0, 1, 1);
            DrawDottedRect(memDC, preview);
        }
    }

    dc.BitBlt(0, 0, client.Width(), client.Height(), &memDC, 0, 0, SRCCOPY);
    memDC.SelectObject(oldBitmap);
}

void CCanvasView::DrawCanvas(CDC& dc, const CRect& clientRect)
{
    const CDib& canvas = m_document->Canvas();
    const CanvasBackground& background = m_document->Background();
    const CPoint origin = CanvasOrigin();
    const int width = clientRect.Width();
    const int height = clientRect.Height();
    const int canvasWidth = canvas.Width();
    const int canvasHeight = canvas.Height();

    // 화면 x → 캔버스 x 표를 한 번만 만든다. (가장 가까운 픽셀: 확대하면 픽셀이 네모로 보인다)
    m_mapX.resize(static_cast<size_t>(width));
    for (int i = 0; i < width; ++i)
    {
        const int cx = FloorDiv(clientRect.left + i - origin.x, m_zoom);
        m_mapX[static_cast<size_t>(i)] = (std::min)(canvasWidth - 1, (std::max)(0, cx));
    }

    m_composeBuffer.resize(static_cast<size_t>(width) * height);
    const auto* pixels = reinterpret_cast<const uint32_t*>(canvas.Bits());
    const uint32_t solid = Pixel::FromColor(background.color);
    const int cell = (std::max)(1, Scale(kCheckerDip));

    const bool floating = m_selection.IsFloating();
    const CRect& floatRect = m_selection.Rect();
    const ImageProc::Image& floatImage = m_selection.Floating();

    for (int y = 0; y < height; ++y)
    {
        const int cy = (std::min)(canvasHeight - 1, (std::max)(0, FloorDiv(clientRect.top + y - origin.y, m_zoom)));
        const uint32_t* in = pixels + static_cast<size_t>(cy) * canvasWidth;
        uint32_t* out = &m_composeBuffer[static_cast<size_t>(y) * width];
        // 격자는 화면 기준이다. 스크롤 위치를 더해 캔버스와 함께 움직이게 한다.
        const int rowParity = ((clientRect.top + y + m_scroll.y) / cell) & 1;
        const bool rowHasFloat = floating && cy >= floatRect.top && cy < floatRect.bottom;
        const uint32_t* floatRow = rowHasFloat ? floatImage.Row(cy - floatRect.top) : nullptr;

        for (int x = 0; x < width; ++x)
        {
            const int cx = m_mapX[static_cast<size_t>(x)];
            uint32_t p = in[cx];
            if ((p >> 24) != 0) // 투명한 부분: 배경과 합성
            {
                uint32_t back = solid;
                if (background.transparent)
                    back = ((((clientRect.left + x + m_scroll.x) / cell) & 1) ^ rowParity) ? kCheckerDark : kCheckerLight;
                p = Pixel::Over(p, back);
            }
            if (floatRow != nullptr && cx >= floatRect.left && cx < floatRect.right) // 떠 있는 선택 영역
            {
                const uint32_t f = floatRow[cx - floatRect.left];
                if ((f >> 24) != 255)
                    p = Pixel::Over(f, p);
            }
            out[x] = p;
        }
    }

    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = width;
    bi.bmiHeader.biHeight = -height; // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    ::SetDIBitsToDevice(dc.GetSafeHdc(), clientRect.left, clientRect.top, width, height, 0, 0, 0, height,
                        m_composeBuffer.data(), &bi, DIB_RGB_COLORS);
}

void CCanvasView::DrawSelectionFrame(CDC& dc)
{
    if (!m_selection.IsActive())
        return;

    // 선택한 픽셀을 가리지 않도록 바깥쪽 1px에 그린다.
    CRect frame = CanvasToClient(m_selection.Rect());
    frame.InflateRect(1, 1);
    DrawDottedRect(dc, frame);
}

// ---------------------------------------------------------------------------
// 캔버스 크기 조절 손잡이
// ---------------------------------------------------------------------------

CRect CCanvasView::HandleRect(Handle handle) const
{
    const CRect canvas = CanvasRectInClient();
    const int size = Scale(kHandleDip);
    switch (handle)
    {
    case Handle::Right:
        return CRect(CPoint(canvas.right + 1, canvas.CenterPoint().y - size / 2), CSize(size, size));
    case Handle::Bottom:
        return CRect(CPoint(canvas.CenterPoint().x - size / 2, canvas.bottom + 1), CSize(size, size));
    case Handle::Corner:
        return CRect(CPoint(canvas.right + 1, canvas.bottom + 1), CSize(size, size));
    case Handle::None:
        break;
    }
    return CRect();
}

CCanvasView::Handle CCanvasView::HitTestHandle(CPoint clientPt) const
{
    if (!HasCanvas())
        return Handle::None;
    for (const Handle handle : { Handle::Corner, Handle::Right, Handle::Bottom })
    {
        CRect r = HandleRect(handle);
        r.InflateRect(Scale(3), Scale(3)); // 작은 손잡이를 잡기 쉽게
        if (r.PtInRect(clientPt))
            return handle;
    }
    return Handle::None;
}

void CCanvasView::DrawResizeHandles(CDC& dc)
{
    CBrush border(kHandleBorder);
    for (const Handle handle : { Handle::Right, Handle::Bottom, Handle::Corner })
    {
        const CRect r = HandleRect(handle);
        dc.FillSolidRect(r, RGB(255, 255, 255));
        dc.FrameRect(r, &border);
    }
}

CSize CCanvasView::ResizePreviewSize(CPoint clientPt) const
{
    const CSize current = m_document->Canvas().Size();
    const CPoint origin = CanvasOrigin();
    const int width = static_cast<int>(std::lround((clientPt.x - origin.x) / m_zoom));
    const int height = static_cast<int>(std::lround((clientPt.y - origin.y) / m_zoom));
    auto clamp = [](int v) { return (std::max)(1, (std::min)(kMaxCanvasDimension, v)); };

    CSize size = current;
    if (m_resizeHandle == Handle::Right || m_resizeHandle == Handle::Corner)
        size.cx = clamp(width);
    if (m_resizeHandle == Handle::Bottom || m_resizeHandle == Handle::Corner)
        size.cy = clamp(height);
    return size;
}

void CCanvasView::InvalidateResizePreview()
{
    Invalidate(FALSE); // 미리보기 테두리가 캔버스 전체에 걸칠 수 있으므로 통째로 다시 그린다
}

void CCanvasView::EndResize(CPoint clientPt, bool apply)
{
    if (m_resizeHandle == Handle::None)
        return;

    const CSize size = apply ? ResizePreviewSize(clientPt) : m_document->Canvas().Size();
    m_resizeHandle = Handle::None; // 캡처를 놓기 전에 상태를 내린다 (OnCaptureChanged 재진입 방지)
    ReleaseStrokeCapture();
    InvalidateResizePreview();

    if (apply && size != m_document->Canvas().Size() && onCanvasResizeRequested)
        onCanvasResizeRequested(size);
    else if (onCanvasResizing)
        onCanvasResizing(CSize(0, 0)); // 끝: 상태 표시줄 비우기
}

// ---------------------------------------------------------------------------
// 마우스
// ---------------------------------------------------------------------------

BOOL CCanvasView::OnEraseBkgnd(CDC* /*pDC*/)
{
    return TRUE; // 배경은 OnPaint에서 모두 그린다 (깜빡임 방지)
}

void CCanvasView::BeginStroke(MouseButton button, CPoint clientPt)
{
    if (m_stroking)
    {
        // 그리는 중에 다른 버튼을 누르면 그림판처럼 지금 획을 취소한다.
        if (button != m_strokeButton)
            CancelStroke();
        return;
    }
    if (m_tool == nullptr || m_settings == nullptr || !HasCanvas() || m_resizeHandle != Handle::None)
        return;

    SetCapture();
    m_stroking = true;
    m_strokeButton = button;
    m_strokeStart = clientPt;
    m_strokeDragged = false;
    m_strokeDirty.SetRectEmpty();

    ToolContext ctx = MakeContext();
    m_tool->OnBegin(ctx, ClientToCanvas(clientPt));
}

void CCanvasView::EndStroke(CPoint clientPt)
{
    if (!m_stroking)
        return;

    // 먼저 상태를 내린다. ReleaseCapture가 OnCaptureChanged를 부르고,
    // OnEnd 안의 콜백(스포이트 → 도구 전환)이 CancelStroke를 부를 수 있기 때문이다.
    m_stroking = false;

    TrackStrokeDrag(clientPt);
    ToolContext ctx = MakeContext();
    m_tool->OnEnd(ctx, ClientToCanvas(clientPt));
    SetPreviewFrame(CRect());
    ReleaseStrokeCapture();

    const CRect dirty = m_strokeDirty;
    m_strokeDirty.SetRectEmpty();
    if (m_document->CommitEdit(dirty) && onCanvasChanged)
        onCanvasChanged();
}

void CCanvasView::CancelStroke()
{
    if (m_resizeHandle != Handle::None)
    {
        EndResize(CPoint(), false);
        return;
    }
    if (!m_stroking)
        return;

    m_stroking = false;
    SetPreviewFrame(CRect());
    ReleaseStrokeCapture();

    if (!m_strokeDirty.IsRectEmpty())
    {
        m_document->RestoreFromShadow(m_strokeDirty);
        InvalidateCanvasRect(m_strokeDirty);
        m_strokeDirty.SetRectEmpty();
    }
}

void CCanvasView::ReleaseStrokeCapture()
{
    if (GetCapture() == this)
        ::ReleaseCapture();
}

void CCanvasView::OnLButtonDown(UINT /*nFlags*/, CPoint point)
{
    if (!m_stroking && m_resizeHandle == Handle::None)
    {
        const Handle handle = HitTestHandle(point);
        if (handle != Handle::None)
        {
            m_resizeHandle = handle;
            m_resizePreview = m_document->Canvas().Size();
            SetCapture();
            InvalidateResizePreview();
            return;
        }
    }
    BeginStroke(MouseButton::Left, point);
}

void CCanvasView::OnLButtonUp(UINT /*nFlags*/, CPoint point)
{
    if (m_resizeHandle != Handle::None)
        EndResize(point, true);
    else if (m_stroking && m_strokeButton == MouseButton::Left)
        EndStroke(point);
}

void CCanvasView::OnRButtonDown(UINT /*nFlags*/, CPoint point)
{
    if (m_resizeHandle != Handle::None)
    {
        EndResize(point, false); // 크기 조절 중 오른쪽 버튼: 취소
        return;
    }
    BeginStroke(MouseButton::Right, point);
}

void CCanvasView::OnRButtonUp(UINT /*nFlags*/, CPoint point)
{
    if (m_stroking && m_strokeButton == MouseButton::Right)
        EndStroke(point);
}

void CCanvasView::OnMouseMove(UINT /*nFlags*/, CPoint point)
{
    if (!m_trackingLeave)
    {
        TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, m_hWnd, 0 };
        m_trackingLeave = ::TrackMouseEvent(&tme) != FALSE;
    }

    if (m_resizeHandle != Handle::None)
    {
        const CSize size = ResizePreviewSize(point);
        if (size != m_resizePreview)
        {
            m_resizePreview = size;
            InvalidateResizePreview();
            if (onCanvasResizing)
                onCanvasResizing(size);
        }
        return;
    }

    const CPoint canvasPt = ClientToCanvas(point);
    if (onCursorMoved)
    {
        const bool inside = HasCanvas() && m_document->Canvas().Bounds().PtInRect(canvasPt);
        onCursorMoved(inside, canvasPt);
    }

    if (m_stroking)
    {
        TrackStrokeDrag(point);
        ToolContext ctx = MakeContext();
        m_tool->OnDrag(ctx, canvasPt);
    }
}

void CCanvasView::OnMouseLeave()
{
    m_trackingLeave = false;
    if (!m_stroking && onCursorMoved)
        onCursorMoved(false, CPoint());
}

BOOL CCanvasView::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
    if (nHitTest == HTCLIENT)
    {
        CPoint pt;
        ::GetCursorPos(&pt);
        ScreenToClient(&pt);

        Handle handle = m_resizeHandle;
        if (handle == Handle::None && !m_stroking)
            handle = HitTestHandle(pt);

        LPCWSTR cursor = IDC_ARROW;
        if (handle == Handle::Right)
            cursor = IDC_SIZEWE;
        else if (handle == Handle::Bottom)
            cursor = IDC_SIZENS;
        else if (handle == Handle::Corner)
            cursor = IDC_SIZENWSE;
        else if (m_tool != nullptr && m_tool->UsesSelection() && m_selection.IsActive()
                 && m_selection.Rect().PtInRect(ClientToCanvas(pt)))
            cursor = IDC_SIZEALL;
        else if (m_stroking || CanvasRectInClient().PtInRect(pt))
            cursor = nullptr; // 그리기: 가운데가 빈 십자

        ::SetCursor(cursor != nullptr ? ::LoadCursor(nullptr, cursor) : CanvasCrossCursor(::GetDpiForWindow(m_hWnd)));
        return TRUE;
    }
    return CWnd::OnSetCursor(pWnd, nHitTest, message);
}

void CCanvasView::OnCaptureChanged(CWnd* pWnd)
{
    if (pWnd != this)
    {
        // 다른 창이 캡처를 가져가면(예: Alt+Tab) 크기 조절은 취소하고, 그리던 획은 그 자리에서 마무리한다.
        if (m_resizeHandle != Handle::None)
        {
            EndResize(CPoint(), false);
        }
        else if (m_stroking)
        {
            CPoint pt;
            ::GetCursorPos(&pt);
            ScreenToClient(&pt);
            EndStroke(pt);
        }
    }
    CWnd::OnCaptureChanged(pWnd);
}
