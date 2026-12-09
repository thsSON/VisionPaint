#include "pch.h"
#include "Vision/FilterSession.h"
#include "Core/PaintDocument.h"
#include "UI/CanvasView.h"

#include <chrono>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

CFilterSession::CFilterSession(CPaintDocument& document, CCanvasView& canvas)
    : m_document(document), m_canvas(canvas)
{
}

CFilterSession::~CFilterSession()
{
    // Commit하지 않고 끝나면(예외 등) 원본으로 되돌린다.
    if (!m_finished && m_changed)
        Restore();
}

ImageProc::ImageView CFilterSession::TargetView() const
{
    if (m_mode == Mode::Floating)
        return m_canvas.Selection().FloatingView();
    const ImageProc::ImageView canvas = m_document.Canvas().View();
    return ImageProc::SubView(canvas, ImageProc::Rect{ m_area.left, m_area.top, m_area.Width(), m_area.Height() });
}

bool CFilterSession::Begin(int margin)
{
    const CDib& canvas = m_document.Canvas();
    if (!canvas.IsValid())
        return false;

    CSelection& selection = m_canvas.Selection();
    if (selection.IsFloating())
    {
        m_mode = Mode::Floating;
        const ImageProc::Image& floating = selection.Floating();
        m_area = CRect(0, 0, floating.Width(), floating.Height());
        m_roi = ImageProc::Rect{ 0, 0, floating.Width(), floating.Height() };
    }
    else
    {
        m_roiCanvas = canvas.Bounds();
        m_mode = Mode::Canvas;
        if (selection.IsActive())
        {
            if (!m_roiCanvas.IntersectRect(&selection.Rect(), canvas.Bounds()))
                return false;
            m_mode = Mode::Region;
        }
        // 이웃을 읽는 필터는 ROI 바깥 margin만큼도 원본이 필요하다.
        m_area = m_roiCanvas;
        m_area.InflateRect(margin, margin);
        m_area.IntersectRect(&m_area, canvas.Bounds());
        m_roi = ImageProc::Rect{ m_roiCanvas.left - m_area.left, m_roiCanvas.top - m_area.top,
                                 m_roiCanvas.Width(), m_roiCanvas.Height() };
    }
    if (m_roi.width <= 0 || m_roi.height <= 0)
        return false;

    try
    {
        m_original = ImageProc::Image::CopyOf(TargetView());
    }
    catch (const std::bad_alloc&)
    {
        return false;
    }
    return true;
}

double CFilterSession::Apply(const Operation& operation)
{
    const auto start = std::chrono::steady_clock::now();
    operation(m_original.View(), TargetView(), m_roi);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    m_changed = true;
    Redraw();
    return ms;
}

void CFilterSession::Restore()
{
    if (!m_changed)
        return;
    const ImageProc::ImageView target = TargetView();
    for (int y = 0; y < target.height; ++y)
        std::copy(m_original.Row(y), m_original.Row(y) + target.width, target.Row(y));
    m_changed = false;
    Redraw();
}

bool CFilterSession::Commit()
{
    m_finished = true;
    if (m_mode == Mode::Floating || !m_changed)
        return false;
    return m_document.CommitEdit(m_roiCanvas);
}

CString CFilterSession::TargetText() const
{
    CString text;
    text.Format(OnSelection() ? L"%d × %dpx, 선택 영역" : L"%d × %dpx", m_roi.width, m_roi.height);
    return text;
}

CString CFilterSession::LogTarget() const
{
    const CDib& canvas = m_document.Canvas();
    CString text;
    switch (m_mode)
    {
    case Mode::Floating:
        text.Format(L"%dx%d floating %dx%d", canvas.Width(), canvas.Height(), m_roi.width, m_roi.height);
        break;
    case Mode::Region:
        text.Format(L"%dx%d ROI(%d,%d,%d,%d)", canvas.Width(), canvas.Height(), m_roiCanvas.left, m_roiCanvas.top,
                    m_roiCanvas.Width(), m_roiCanvas.Height());
        break;
    default:
        text.Format(L"%dx%d", canvas.Width(), canvas.Height());
        break;
    }
    return text;
}

void CFilterSession::Redraw()
{
    if (m_mode == Mode::Floating)
        m_canvas.RedrawCanvasRect(m_canvas.Selection().Rect());
    else
        m_canvas.RedrawCanvasRect(m_roiCanvas);
}
