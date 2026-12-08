#pragma once

#include "Core/Selection.h"
#include "Tools/Tool.h"

class CPaintDocument;

// 캔버스를 표시하고 마우스 입력을 현재 도구에 전달하는 자식 창.
// 화면(클라이언트) 좌표 ↔ 캔버스 좌표 변환은 이 클래스에서만 한다. (M3에서 스크롤/줌 추가)
//
// 한 번의 "획"(버튼 누름 → 끌기 → 뗌) 동안 도구가 바꾼 영역을 모아 두었다가,
// 버튼을 떼면 문서에 확정(실행 취소 기록)하고, 취소하면 획 시작 전으로 되돌린다.
class CCanvasView : public CWnd
{
public:
    BOOL Create(CWnd* parent, UINT id);

    void SetDocument(CPaintDocument* document) { m_document = document; }
    void SetTool(ITool* tool);
    void SetToolSettings(ToolSettings* settings) { m_settings = settings; }

    // 문서를 새로 만들거나 열었을 때, 실행 취소 등으로 캔버스 전체가 바뀌었을 때 호출한다.
    void OnDocumentReset();

    bool IsStroking() const { return m_stroking; }
    // 진행 중인 획을 버리고 획 시작 전 상태로 되돌린다. (Esc)
    void CancelStroke();

    // 선택 영역. 명령(복사, 자르기 등)은 대화 상자가 처리하고, 이 창은 표시와 마우스 조작을 맡는다.
    CSelection& Selection() { return m_selection; }
    // 떠 있는 선택 영역을 내려놓고 선택을 해제한다. 문서가 바뀌었으면 true.
    bool CommitSelection();
    // 선택 영역의 내용을 지운다(투명하게). 문서가 바뀌었으면 true.
    bool DeleteSelection();
    void SelectAll();
    void PasteFloating(ImageProc::Image&& image, CPoint topLeft);
    // 선택 영역의 상태가 바뀐 뒤 호출한다. 이전과 지금 선택 영역 부분을 다시 그린다.
    void NotifySelectionChanged();

    CPoint ClientToCanvas(CPoint pt) const;
    CRect CanvasToClient(const CRect& rect) const;

    // 커서가 움직일 때: (캔버스 안인지, 캔버스 좌표)
    std::function<void(bool, CPoint)> onCursorMoved;
    // 획이 끝나 캔버스 변경이 확정됐을 때
    std::function<void()> onCanvasChanged;
    // 스포이트가 색을 골랐을 때
    std::function<void()> onColorPicked;

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnRButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnRButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnMouseLeave();
    afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
    afx_msg void OnCaptureChanged(CWnd* pWnd);

    DECLARE_MESSAGE_MAP()

private:
    bool HasCanvas() const;
    int Margin() const;
    CPoint CanvasOrigin() const;
    CRect CanvasRectInClient() const;
    // 캔버스의 clientRect 부분을 배경(단색 또는 격자)과 합성해서 dc에 그린다.
    void DrawCanvas(CDC& dc, const CRect& clientRect);
    ToolContext MakeContext();
    void InvalidateCanvasRect(const CRect& canvasRect);
    void DrawSelectionFrame(CDC& dc);

    void BeginStroke(MouseButton button, CPoint clientPt);
    void EndStroke(CPoint clientPt);
    void ReleaseStrokeCapture();

    CPaintDocument* m_document = nullptr;
    ITool* m_tool = nullptr;
    ToolSettings* m_settings = nullptr;

    bool m_stroking = false;
    MouseButton m_strokeButton = MouseButton::Left;
    CRect m_strokeDirty; // 이번 획에서 바뀐 캔버스 영역
    std::vector<uint32_t> m_composeBuffer; // 화면 합성용 (매번 할당하지 않도록 재사용)
    CSelection m_selection;
    CRect m_drawnSelection; // 마지막으로 그린 선택 영역 (지울 때 다시 그릴 범위)
    bool m_trackingLeave = false;
};
