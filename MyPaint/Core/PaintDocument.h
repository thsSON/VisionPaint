#pragma once

#include "Core/CommandHistory.h"
#include "Core/Dib.h"

// 그림 한 장의 상태: 캔버스 비트맵, 실행 취소 기록, 파일 경로, 변경 여부.
// 창(UI)에 대해서는 알지 못한다.
//
// 편집 방식:
//   도구는 캔버스에 바로 그린다. 문서는 "마지막으로 확정된 상태"의 사본(shadow)을 들고 있어서
//   - RestoreFromShadow(): 진행 중인 편집을 되돌리고 (도형 미리보기, Esc 취소)
//   - CommitEdit(): 바뀐 영역의 전/후 픽셀로 실행 취소 기록을 만든다.
class CPaintDocument
{
public:
    bool New(int width, int height);
    bool Open(const CString& path, CString& error);
    bool SaveAs(const CString& path, CString& error);

    CDib& Canvas() { return m_canvas; }
    const CDib& Canvas() const { return m_canvas; }

    void RestoreFromShadow(const CRect& rect);
    // 실제로 바뀐 픽셀이 있어서 기록했으면 true.
    bool CommitEdit(const CRect& dirty);

    bool CanUndo() const { return m_history.CanUndo(); }
    bool CanRedo() const { return m_history.CanRedo(); }
    bool Undo();
    bool Redo();

    const CString& Path() const { return m_path; }
    bool HasPath() const { return !m_path.IsEmpty(); }
    CString DisplayName() const;

    bool IsModified() const { return m_history.StateId() != m_savedStateId; }

private:
    void ResetHistory();

    CDib m_canvas;
    CDib m_shadow;
    CCommandHistory m_history;
    uint64_t m_savedStateId = 0;
    CString m_path;
};
