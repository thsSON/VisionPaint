#include "pch.h"
#include "Core/Selection.h"
#include "Core/PaintDocument.h"
#include "ImageProc/Geometry.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    ImageProc::Rect ToRect(const CRect& r)
    {
        return ImageProc::Rect{ r.left, r.top, r.Width(), r.Height() };
    }
}

void CSelection::SetRect(const CRect& rect)
{
    ASSERT(!IsFloating());
    m_rect = rect;
    m_rect.NormalizeRect();
}

bool CSelection::Lift(CPaintDocument& document)
{
    if (IsFloating())
        return true;

    CDib& canvas = document.Canvas();
    CRect r;
    if (!r.IntersectRect(&m_rect, canvas.Bounds()))
        return false;

    m_floating = ImageProc::Crop(canvas.View(), ToRect(r));
    canvas.FillRect(r, Pixel::kTransparent);
    m_source = r;
    m_rect = r;
    return true;
}

void CSelection::SetFloating(ImageProc::Image&& image, CPoint topLeft)
{
    m_floating = std::move(image);
    m_source.SetRectEmpty();
    m_rect = CRect(topLeft, CSize(m_floating.Width(), m_floating.Height()));
}

void CSelection::MoveTo(CPoint topLeft)
{
    m_rect = CRect(topLeft, m_rect.Size());
}

bool CSelection::Transform(CPaintDocument& document,
                           const std::function<ImageProc::Image(const ImageProc::ImageView&)>& operation)
{
    if (!IsActive() || !Lift(document))
        return false;

    ImageProc::Image result = operation(m_floating.View());
    if (!result.IsValid())
        return false;
    m_floating = std::move(result);
    m_rect = CRect(m_rect.TopLeft(), CSize(m_floating.Width(), m_floating.Height()));
    return true;
}

bool CSelection::Drop(CPaintDocument& document)
{
    if (!IsFloating())
    {
        Reset();
        return false;
    }

    CDib& canvas = document.Canvas();
    CRect target;
    if (target.IntersectRect(&m_rect, canvas.Bounds()))
    {
        auto* pixels = reinterpret_cast<uint32_t*>(canvas.Bits());
        for (int y = target.top; y < target.bottom; ++y)
        {
            const uint32_t* src = m_floating.Row(y - m_rect.top);
            uint32_t* dst = pixels + static_cast<size_t>(y) * canvas.Width();
            for (int x = target.left; x < target.right; ++x)
                dst[x] = Pixel::Composite(src[x - m_rect.left], dst[x]);
        }
    }

    CRect dirty;
    dirty.UnionRect(&m_source, &target); // 빈 사각형은 무시된다
    Reset();
    return document.CommitEdit(dirty);
}

bool CSelection::Delete(CPaintDocument& document)
{
    if (!IsActive())
        return false;

    CRect dirty = m_source; // 떠 있으면 원래 자리는 이미 비워져 있다
    if (!IsFloating())
    {
        if (dirty.IntersectRect(&m_rect, document.Canvas().Bounds()))
            document.Canvas().FillRect(dirty, Pixel::kTransparent);
    }
    Reset();
    return document.CommitEdit(dirty);
}

ImageProc::Image CSelection::Content(CPaintDocument& document) const
{
    if (IsFloating())
        return m_floating;
    return ImageProc::Crop(document.Canvas().View(), ToRect(m_rect));
}

void CSelection::Reset()
{
    m_rect.SetRectEmpty();
    m_source.SetRectEmpty();
    m_floating = ImageProc::Image();
}
