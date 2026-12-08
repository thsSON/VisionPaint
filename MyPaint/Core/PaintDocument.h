#pragma once

#include "Core/Dib.h"

// 그림 한 장의 상태: 캔버스 비트맵, 파일 경로, 변경 여부.
// 창(UI)에 대해서는 알지 못한다.
class CPaintDocument
{
public:
    bool New(int width, int height);
    bool Open(const CString& path, CString& error);
    bool SaveAs(const CString& path, CString& error);

    CDib& Canvas() { return m_canvas; }
    const CDib& Canvas() const { return m_canvas; }

    const CString& Path() const { return m_path; }
    bool HasPath() const { return !m_path.IsEmpty(); }
    CString DisplayName() const;

    bool IsModified() const { return m_modified; }
    void SetModified(bool modified) { m_modified = modified; }

private:
    CDib m_canvas;
    CString m_path;
    bool m_modified = false;
};
