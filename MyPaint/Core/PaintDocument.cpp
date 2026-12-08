#include "pch.h"
#include "Core/PaintDocument.h"
#include "Utils/ImageIO.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

bool CPaintDocument::New(int width, int height)
{
    CDib canvas;
    if (!canvas.Create(width, height, Pixel::kTransparent))
        return false;

    m_canvas.Swap(canvas);
    m_background = CanvasBackground{};
    m_path.Empty();
    ResetHistory();
    return true;
}

bool CPaintDocument::Open(const CString& path, CString& error)
{
    CDib canvas;
    bool hasTransparency = false;
    if (!ImageIO::Load(path, canvas, hasTransparency, error))
        return false;

    m_canvas.Swap(canvas);
    // 투명한 픽셀이 있는 그림은 격자 배경으로 열어 투명한 부분이 보이게 한다.
    m_background = CanvasBackground{};
    m_background.transparent = hasTransparency;
    m_path = path;
    ResetHistory();
    return true;
}

bool CPaintDocument::SaveAs(const CString& path, CString& error)
{
    if (!ImageIO::Save(path, m_canvas, m_background, error))
        return false;

    m_path = path;
    m_savedStateId = m_history.StateId();
    return true;
}

void CPaintDocument::ResetHistory()
{
    m_shadow.CopyFrom(m_canvas);
    m_history.Clear();
    m_savedStateId = m_history.StateId();
}

void CPaintDocument::RestoreFromShadow(const CRect& rect)
{
    CRect r;
    if (r.IntersectRect(&rect, m_canvas.Bounds()))
        m_canvas.CopyRegionFrom(m_shadow, r);
}

bool CPaintDocument::CommitEdit(const CRect& dirty)
{
    CRect r;
    if (!r.IntersectRect(&dirty, m_canvas.Bounds()))
        return false;

    std::vector<uint32_t> before = m_shadow.ReadRegion(r);
    std::vector<uint32_t> after = m_canvas.ReadRegion(r);
    if (before == after)
        return false; // 같은 색으로 덧칠한 경우 등: 기록할 변경 없음

    m_history.Push(std::make_unique<CRegionCommand>(r, std::move(before), std::move(after)));
    m_shadow.CopyRegionFrom(m_canvas, r);
    return true;
}

bool CPaintDocument::ReplaceCanvas(ImageProc::Image&& image)
{
    if (!image.IsValid() || static_cast<long long>(image.Width()) * image.Height() > CDib::kMaxPixels)
        return false;

    try
    {
        CCanvasReplaceCommand::Snapshot before{ m_canvas.Width(), m_canvas.Height(), m_canvas.ReadRegion(m_canvas.Bounds()) };
        CCanvasReplaceCommand::Snapshot after{ image.Width(), image.Height(), image.ReleasePixels() };

        CDib canvas;
        if (!canvas.Assign(after.width, after.height, after.pixels.data()))
            return false;
        CDib shadow;
        if (!shadow.CopyFrom(canvas))
            return false;

        m_history.Push(std::make_unique<CCanvasReplaceCommand>(std::move(before), std::move(after)));
        m_canvas.Swap(canvas);
        m_shadow.Swap(shadow);
        return true;
    }
    catch (const std::bad_alloc&)
    {
        return false;
    }
}

void CPaintDocument::SyncShadow(const CRect& changed)
{
    if (m_shadow.Size() != m_canvas.Size())
        m_shadow.CopyFrom(m_canvas);
    else
        m_shadow.CopyRegionFrom(m_canvas, changed);
}

bool CPaintDocument::SetBackground(const CanvasBackground& background)
{
    if (background == m_background)
        return false;

    m_history.Push(std::make_unique<CBackgroundCommand>(m_background, background));
    m_background = background;
    return true;
}

COLORREF CPaintDocument::VisibleColorAt(CPoint pt) const
{
    if (!m_canvas.Bounds().PtInRect(pt))
        return CLR_INVALID;
    return Pixel::ToColor(Pixel::Over(m_canvas.PixelAt(pt.x, pt.y), m_background.FlattenColor()));
}

bool CPaintDocument::Undo()
{
    EditTarget target = Target();
    CRect changed;
    if (!m_history.Undo(target, changed))
        return false;
    SyncShadow(changed);
    return true;
}

bool CPaintDocument::Redo()
{
    EditTarget target = Target();
    CRect changed;
    if (!m_history.Redo(target, changed))
        return false;
    SyncShadow(changed);
    return true;
}

CString CPaintDocument::DisplayName() const
{
    if (m_path.IsEmpty())
        return L"제목 없음";

    const int slash = (std::max)(m_path.ReverseFind(L'\\'), m_path.ReverseFind(L'/'));
    return m_path.Mid(slash + 1);
}
