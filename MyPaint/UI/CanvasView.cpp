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

void CCanvasView::OnDocumentReset()
{
    if (m_stroking)
    {
        m_stroking = false;
        if (GetCapture() == this)
            ::ReleaseCapture();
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
        [this](const CRect& r) { InvalidateCanvasRect(r); },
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

    if (HasCanvas())
    {
        const CDib& canvas = m_document->Canvas();
        const CRect canvasRect = CanvasRectInClient();
        ::BitBlt(memDC.GetSafeHdc(), canvasRect.left, canvasRect.top, canvas.Width(), canvas.Height(),
                 canvas.GetDC(), 0, 0, SRCCOPY);
    }

    dc.BitBlt(0, 0, client.Width(), client.Height(), &memDC, 0, 0, SRCCOPY);
    memDC.SelectObject(oldBitmap);
}

BOOL CCanvasView::OnEraseBkgnd(CDC* /*pDC*/)
{
    return TRUE; // 배경은 OnPaint에서 모두 그린다 (깜빡임 방지)
}

void CCanvasView::BeginStroke(MouseButton button, CPoint clientPt)
{
    if (m_stroking || m_tool == nullptr || m_settings == nullptr || !HasCanvas())
        return;

    SetCapture();
    m_stroking = true;
    m_strokeButton = button;

    ToolContext ctx = MakeContext();
    m_tool->OnBegin(ctx, ClientToCanvas(clientPt));
}

void CCanvasView::EndStroke(CPoint clientPt)
{
    if (!m_stroking)
        return;

    // ReleaseCapture가 OnCaptureChanged를 부르므로 먼저 상태를 내린다.
    m_stroking = false;

    ToolContext ctx = MakeContext();
    const bool changed = m_tool->OnEnd(ctx, ClientToCanvas(clientPt));

    if (GetCapture() == this)
        ::ReleaseCapture();

    if (changed)
    {
        m_document->SetModified(true);
        if (onCanvasChanged)
            onCanvasChanged();
    }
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
