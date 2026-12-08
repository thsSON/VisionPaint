#include "pch.h"
#include "UI/CanvasView.h"
#include "Core/PaintDocument.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    const COLORREF kWorkspaceColor = RGB(203, 213, 228);
    constexpr int kMarginDip = 8; // 96 DPI 기준 캔버스 바깥 여백
    constexpr int kCheckerDip = 8; // 투명 배경 격자 한 칸 크기
    constexpr uint32_t kCheckerLight = 0xFFFFFF;
    constexpr uint32_t kCheckerDark = 0xD9D9D9;

    bool IsShiftDown()
    {
        return (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
    }
}

BEGIN_MESSAGE_MAP(CCanvasView, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
    ON_WM_RBUTTONDOWN()
    ON_WM_RBUTTONUP()
    ON_WM_MOUSEMOVE()
    ON_WM_MOUSELEAVE()
    ON_WM_SETCURSOR()
    ON_WM_CAPTURECHANGED()
END_MESSAGE_MAP()

BOOL CCanvasView::Create(CWnd* parent, UINT id)
{
    const CString className = AfxRegisterWndClass(0, ::LoadCursor(nullptr, IDC_ARROW), nullptr, nullptr);
    return CWnd::CreateEx(0, className, nullptr, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                          CRect(0, 0, 0, 0), parent, id);
}

void CCanvasView::SetTool(ITool* tool)
{
    CancelStroke();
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
    Invalidate(FALSE);
}

bool CCanvasView::HasCanvas() const
{
    return m_document != nullptr && m_document->Canvas().IsValid();
}

int CCanvasView::Margin() const
{
    return ::MulDiv(kMarginDip, static_cast<int>(::GetDpiForWindow(m_hWnd)), 96);
}

CPoint CCanvasView::CanvasOrigin() const
{
    const int margin = Margin();
    return CPoint(margin, margin);
}

CPoint CCanvasView::ClientToCanvas(CPoint pt) const
{
    const CPoint origin = CanvasOrigin();
    return CPoint(pt.x - origin.x, pt.y - origin.y);
}

CRect CCanvasView::CanvasToClient(const CRect& rect) const
{
    CRect result = rect;
    result.OffsetRect(CanvasOrigin());
    return result;
}

CRect CCanvasView::CanvasRectInClient() const
{
    if (!HasCanvas())
        return CRect();
    return CanvasToClient(m_document->Canvas().Bounds());
}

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
    };
}

void CCanvasView::InvalidateCanvasRect(const CRect& canvasRect)
{
    CRect r = CanvasToClient(canvasRect);
    r.InflateRect(1, 1);
    InvalidateRect(&r, FALSE);
}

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

    // 다시 그려야 하는 부분만 배경과 합성한다. (그리는 중에는 붓 주변 작은 영역만 갱신된다)
    CRect visible;
    if (HasCanvas() && visible.IntersectRect(CanvasRectInClient(), &dc.m_ps.rcPaint))
        DrawCanvas(memDC, visible);

    dc.BitBlt(0, 0, client.Width(), client.Height(), &memDC, 0, 0, SRCCOPY);
    memDC.SelectObject(oldBitmap);
}

void CCanvasView::DrawCanvas(CDC& dc, const CRect& clientRect)
{
    const CDib& canvas = m_document->Canvas();
    const CanvasBackground& background = m_document->Background();
    const CPoint origin = CanvasOrigin();
    const CRect src(clientRect.left - origin.x, clientRect.top - origin.y,
                    clientRect.right - origin.x, clientRect.bottom - origin.y);
    const int width = src.Width();
    const int height = src.Height();

    m_composeBuffer.resize(static_cast<size_t>(width) * height);
    const auto* pixels = reinterpret_cast<const uint32_t*>(canvas.Bits());
    const uint32_t solid = Pixel::FromColor(background.color);
    const int cell = (std::max)(1, ::MulDiv(kCheckerDip, static_cast<int>(::GetDpiForWindow(m_hWnd)), 96));

    for (int y = 0; y < height; ++y)
    {
        const int cy = src.top + y;
        const uint32_t* in = pixels + static_cast<size_t>(cy) * canvas.Width() + src.left;
        uint32_t* out = &m_composeBuffer[static_cast<size_t>(y) * width];
        const int rowParity = (cy / cell) & 1;
        for (int x = 0; x < width; ++x)
        {
            const uint32_t p = in[x];
            if ((p >> 24) == 0)
            {
                out[x] = p; // 불투명 픽셀이 대부분이므로 먼저 확인한다
                continue;
            }
            uint32_t back = solid;
            if (background.transparent)
                back = ((((src.left + x) / cell) & 1) ^ rowParity) ? kCheckerDark : kCheckerLight;
            out[x] = Pixel::Over(p, back);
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
    if (m_tool == nullptr || m_settings == nullptr || !HasCanvas())
        return;

    SetCapture();
    m_stroking = true;
    m_strokeButton = button;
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

    ToolContext ctx = MakeContext();
    m_tool->OnEnd(ctx, ClientToCanvas(clientPt));
    ReleaseStrokeCapture();

    const CRect dirty = m_strokeDirty;
    m_strokeDirty.SetRectEmpty();
    if (m_document->CommitEdit(dirty) && onCanvasChanged)
        onCanvasChanged();
}

void CCanvasView::CancelStroke()
{
    if (!m_stroking)
        return;

    m_stroking = false;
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
    BeginStroke(MouseButton::Left, point);
}

void CCanvasView::OnLButtonUp(UINT /*nFlags*/, CPoint point)
{
    if (m_stroking && m_strokeButton == MouseButton::Left)
        EndStroke(point);
}

void CCanvasView::OnRButtonDown(UINT /*nFlags*/, CPoint point)
{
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

    const CPoint canvasPt = ClientToCanvas(point);
    if (onCursorMoved)
    {
        const bool inside = HasCanvas() && m_document->Canvas().Bounds().PtInRect(canvasPt);
        onCursorMoved(inside, canvasPt);
    }

    if (m_stroking)
    {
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
        const bool overCanvas = m_stroking || CanvasRectInClient().PtInRect(pt);
        ::SetCursor(::LoadCursor(nullptr, overCanvas ? IDC_CROSS : IDC_ARROW));
        return TRUE;
    }
    return CWnd::OnSetCursor(pWnd, nHitTest, message);
}

void CCanvasView::OnCaptureChanged(CWnd* pWnd)
{
    // 다른 창이 캡처를 가져가면(예: Alt+Tab) 그리던 획을 그 자리에서 마무리한다.
    if (m_stroking && pWnd != this)
    {
        CPoint pt;
        ::GetCursorPos(&pt);
        ScreenToClient(&pt);
        EndStroke(pt);
    }
    CWnd::OnCaptureChanged(pWnd);
}
