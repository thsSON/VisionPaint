#include "pch.h"
#include "Core/PaintDocument.h"
#include "Utils/ImageIO.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

bool CPaintDocument::New(int width, int height)
{
    CDib canvas;
    if (!canvas.Create(width, height, RGB(255, 255, 255)))
        return false;

    m_canvas.Swap(canvas);
    m_path.Empty();
    ResetHistory();
    return true;
}

bool CPaintDocument::Open(const CString& path, CString& error)
{
    CDib canvas;
    if (!ImageIO::Load(path, canvas, error))
        return false;

    m_canvas.Swap(canvas);
    m_path = path;
    ResetHistory();
    return true;
}

bool CPaintDocument::SaveAs(const CString& path, CString& error)
{
    if (!ImageIO::Save(path, m_canvas, error))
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

bool CPaintDocument::Undo()
{
    CRect changed;
    if (!m_history.Undo(m_canvas, changed))
        return false;
    m_shadow.CopyRegionFrom(m_canvas, changed);
    return true;
}

bool CPaintDocument::Redo()
{
    CRect changed;
    if (!m_history.Redo(m_canvas, changed))
        return false;
    m_shadow.CopyRegionFrom(m_canvas, changed);
    return true;
}

CString CPaintDocument::DisplayName() const
{
    if (m_path.IsEmpty())
        return L"제목 없음";

    const int slash = (std::max)(m_path.ReverseFind(L'\\'), m_path.ReverseFind(L'/'));
    return m_path.Mid(slash + 1);
}
