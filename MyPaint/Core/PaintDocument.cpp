#include "pch.h"
#include "Core/PaintDocument.h"
#include "Utils/ImageIO.h"

bool CPaintDocument::New(int width, int height)
{
    CDib canvas;
    if (!canvas.Create(width, height, RGB(255, 255, 255)))
        return false;

    m_canvas.Swap(canvas);
    m_path.Empty();
    m_modified = false;
    return true;
}

bool CPaintDocument::Open(const CString& path, CString& error)
{
    CDib canvas;
    if (!ImageIO::Load(path, canvas, error))
        return false;

    m_canvas.Swap(canvas);
    m_path = path;
    m_modified = false;
    return true;
}

bool CPaintDocument::SaveAs(const CString& path, CString& error)
{
    if (!ImageIO::Save(path, m_canvas, error))
        return false;

    m_path = path;
    m_modified = false;
    return true;
}

CString CPaintDocument::DisplayName() const
{
    if (m_path.IsEmpty())
        return L"제목 없음";

    const int slash = (std::max)(m_path.ReverseFind(L'\\'), m_path.ReverseFind(L'/'));
    return m_path.Mid(slash + 1);
}
