#pragma once

#include "Core/CommandHistory.h"
#include "Core/Dib.h"

// 그림 한 장의 상태: 캔버스 비트맵, 배경, 실행 취소 기록, 파일 경로, 변경 여부.
// 창(UI)에 대해서는 알지 못한다.
//
// 편집 방식:
//   도구는 캔버스에 바로 그린다. 문서는 "마지막으로 확정된 상태"의 사본(shadow)을 들고 있어서
//   - RestoreFromShadow(): 진행 중인 편집을 되돌리고 (도형 미리보기, Esc 취소)
//   - CommitEdit(): 바뀐 영역의 전/후 픽셀로 실행 취소 기록을 만든다.
//
// 캔버스와 배경:
//   캔버스 픽셀은 투명도를 가진다(Pixel 참고). 새 캔버스는 모두 투명하고, 투명한 곳에는 배경이 보인다.
//   지우개는 픽셀을 투명하게 만들므로 "배경색으로 지우는" 효과가 나고, 배경을 바꾸면 빈 곳 전체가 바뀐다.
class CPaintDocument
{
public:
    bool New(int width, int height);
    bool Open(const CString& path, CString& error);
    bool SaveAs(const CString& path, CString& error);

    CDib& Canvas() { return m_canvas; }
    const CDib& Canvas() const { return m_canvas; }
    const CanvasBackground& Background() const { return m_background; }

    // 배경을 바꾸고 실행 취소 기록을 남긴다. 바뀌었으면 true.
    bool SetBackground(const CanvasBackground& background);
    // 화면에 보이는 색 (배경과 합성한 결과). 투명 배경은 흰색으로 본다.
    COLORREF VisibleColorAt(CPoint pt) const;

    void RestoreFromShadow(const CRect& rect);
    // 실제로 바뀐 픽셀이 있어서 기록했으면 true.
    bool CommitEdit(const CRect& dirty);

    // 캔버스 전체를 image로 바꾸고(크기가 달라도 됨) 실행 취소 기록을 남긴다.
    // 메모리가 부족하면 false이고 캔버스는 그대로다.
    bool ReplaceCanvas(ImageProc::Image&& image);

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
    // 실행 취소/다시 실행 뒤 shadow를 캔버스와 맞춘다.
    void SyncShadow(const CRect& changed);
    EditTarget Target() { return EditTarget{ m_canvas, m_background }; }

    CDib m_canvas;
    CDib m_shadow;
    CanvasBackground m_background;
    CCommandHistory m_history;
    uint64_t m_savedStateId = 0;
    CString m_path;
};
