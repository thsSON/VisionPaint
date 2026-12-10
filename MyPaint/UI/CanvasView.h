#pragma once

#include "Core/Selection.h"
#include "Tools/Tool.h"

class CPaintDocument;

// 캔버스를 표시하고 마우스 입력을 현재 도구에 전달하는 자식 창.
// 화면(클라이언트) 좌표 ↔ 캔버스 좌표 변환(줌, 스크롤)은 이 클래스에서만 한다. 도구는 캔버스 좌표만 안다.
//
// 한 번의 "획"(버튼 누름 → 끌기 → 뗌) 동안 도구가 바꾼 영역을 모아 두었다가,
// 버튼을 떼면 문서에 확정(실행 취소 기록)하고, 취소하면 획 시작 전으로 되돌린다.
//
// 캔버스 오른쪽, 아래쪽, 오른쪽 아래 모서리의 손잡이를 끌면 캔버스 크기를 바꿀 수 있다.
// (실제 변경은 onCanvasResizeRequested를 받은 대화 상자가 한다)
class CCanvasView : public CWnd
{
public:
    BOOL Create(CWnd* parent, UINT id);

    void SetDocument(CPaintDocument* document) { m_document = document; }
    void SetTool(ITool* tool);
    void SetToolSettings(ToolSettings* settings) { m_settings = settings; }
    // 색이나 글꼴이 바뀌었을 때 (열려 있는 글 상자에 반영)
    void OnToolSettingsChanged();

    // 실행 취소, 회전 등으로 캔버스 내용이나 크기가 바뀌었을 때. 줌은 유지한다.
    void OnDocumentReset();
    // 새 문서를 열었을 때. 창보다 큰 그림은 창에 맞추고, 아니면 100%로 보인다.
    void ResetView();

    bool IsStroking() const { return m_stroking || m_resizeHandle != Handle::None; }
    // 진행 중인 획(또는 캔버스 크기 조절)을 버리고 시작 전 상태로 되돌린다. (Esc)
    void CancelStroke();

    // 선택 영역. 명령(복사, 자르기 등)은 대화 상자가 처리하고, 이 창은 표시와 마우스 조작을 맡는다.
    CSelection& Selection() { return m_selection; }
    // 떠 있는 선택 영역을 내려놓고 선택을 해제한다. 문서가 바뀌었으면 true.
    bool CommitSelection();
    // 편집 중인 글과 선택 영역을 모두 확정한다. 문서 전체를 다루는 명령(저장, 실행 취소 등) 전에 부른다.
    bool CommitPendingEdits();

    // 텍스트 도구의 글 상자
    bool IsTextEditing() const { return m_textEdit.GetSafeHwnd() != nullptr; }
    HWND TextEditHwnd() const { return m_textEdit.GetSafeHwnd(); }
    void BeginText(const CRect& canvasBox);
    // 글 상자의 글을 캔버스에 그리고 닫는다. 글 상자가 있었으면 true.
    bool CommitText();
    // 선택 영역의 내용을 지운다(투명하게). 문서가 바뀌었으면 true.
    bool DeleteSelection();
    void SelectAll();
    void PasteFloating(ImageProc::Image&& image, CPoint topLeft);
    // 선택 영역의 상태가 바뀐 뒤 호출한다. 이전과 지금 선택 영역 부분을 다시 그린다.
    void NotifySelectionChanged();
    // 캔버스의 rect 부분을 다시 그린다. (캔버스 픽셀을 직접 바꾼 뒤)
    void RedrawCanvasRect(const CRect& canvasRect) { InvalidateCanvasRect(canvasRect); }

    // 줌 (1.0 = 100%)
    double Zoom() const { return m_zoom; }
    void ZoomIn();
    void ZoomOut();
    void ZoomTo(double zoom);
    void ZoomToFit();

    // 화면 좌표의 왼쪽 위 캔버스 픽셀 (붙여넣기 위치 등)
    CPoint VisibleCanvasTopLeft() const;

    CPoint ClientToCanvas(CPoint pt) const;
    CRect CanvasToClient(const CRect& rect) const;

    // 커서가 움직일 때: (캔버스 안인지, 캔버스 좌표)
    std::function<void(bool, CPoint)> onCursorMoved;
    // 획이 끝나 캔버스 변경이 확정됐을 때
    std::function<void()> onCanvasChanged;
    // 스포이트가 색을 골랐을 때
    std::function<void()> onColorPicked;
    // 줌이 바뀌었을 때
    std::function<void()> onZoomChanged;
    // 손잡이를 끄는 중(새 크기)과 놓았을 때(새 크기로 바꿔 달라는 요청)
    std::function<void(CSize)> onCanvasResizing;
    std::function<void(CSize)> onCanvasResizeRequested;
    // 선택 영역이 바뀌었을 때 (히스토그램 ROI 갱신)
    std::function<void()> onSelectionChanged;

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
    afx_msg void OnVScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
    afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint pt);
    afx_msg void OnMouseHWheel(UINT nFlags, short zDelta, CPoint pt);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnRButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnRButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnMouseLeave();
    afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
    afx_msg void OnCaptureChanged(CWnd* pWnd);
    afx_msg void OnTextChanged();
    afx_msg HBRUSH OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor);

    DECLARE_MESSAGE_MAP()

private:
    enum class Handle
    {
        None,
        Right,
        Bottom,
        Corner,
    };

    bool HasCanvas() const;
    int Scale(int dip) const;
    int Margin() const { return Scale(8); }
    // 캔버스 (0, 0)의 클라이언트 좌표 (스크롤 반영)
    CPoint CanvasOrigin() const;
    CRect CanvasRectInClient() const;
    // 줌을 적용한 캔버스와 여백을 합친 전체 크기 (스크롤 범위)
    CSize ContentSize() const;

    void UpdateScrollBars();
    void ScrollTo(CPoint position);
    void ScrollBy(int dx, int dy);
    // 클라이언트 좌표 anchor 아래의 캔버스 지점이 그대로 있도록 줌을 바꾼다.
    void SetZoomAround(double zoom, CPoint anchor);

    // 캔버스의 clientRect 부분을 줌에 맞게 배경(단색 또는 격자), 떠 있는 선택 영역과 합성해서 dc에 그린다.
    void DrawCanvas(CDC& dc, const CRect& clientRect);
    void DrawSelectionFrame(CDC& dc);
    void DrawResizeHandles(CDC& dc);

    CRect HandleRect(Handle handle) const;
    Handle HitTestHandle(CPoint clientPt) const;
    CSize ResizePreviewSize(CPoint clientPt) const;
    void InvalidateResizePreview();
    void EndResize(CPoint clientPt, bool apply);

    ToolContext MakeContext();
    void TrackStrokeDrag(CPoint clientPt);
    void InvalidateCanvasRect(const CRect& canvasRect);
    void SetPreviewFrame(const CRect& canvasRect);

    // 줌·글꼴·내용에 맞춰 글 상자 창의 위치, 크기, 글꼴을 맞춘다.
    void LayoutTextEdit();
    void DestroyTextEdit();

    void BeginStroke(MouseButton button, CPoint clientPt);
    void EndStroke(CPoint clientPt);
    void ReleaseStrokeCapture();

    CPaintDocument* m_document = nullptr;
    ITool* m_tool = nullptr;
    ToolSettings* m_settings = nullptr;

    double m_zoom = 1.0;
    CPoint m_scroll; // 스크롤 위치 (클라이언트 픽셀)

    bool m_stroking = false;
    MouseButton m_strokeButton = MouseButton::Left;
    CPoint m_strokeStart;         // 획을 시작한 클라이언트 좌표
    bool m_strokeDragged = false; // 시작점에서 드래그 거리 이상 움직였는지
    CRect m_strokeDirty; // 이번 획에서 바뀐 캔버스 영역

    Handle m_resizeHandle = Handle::None; // 끌고 있는 크기 조절 손잡이
    CSize m_resizePreview;                // 끄는 중인 새 캔버스 크기

    std::vector<uint32_t> m_composeBuffer; // 화면 합성용 (매번 할당하지 않도록 재사용)
    std::vector<int> m_mapX;               // 화면 x → 캔버스 x (줌)
    CSelection m_selection;
    CRect m_drawnSelection; // 마지막으로 그린 선택 영역 (지울 때 다시 그릴 범위)
    CRect m_previewFrame;   // 도구가 끄는 중인 사각형 미리보기 (캔버스 좌표, 텍스트 상자 등)
    bool m_trackingLeave = false;

    CEdit m_textEdit;
    CRect m_textBox;      // 글 상자 (캔버스 좌표)
    CFont m_textFont;     // 줌을 적용한 화면용 글꼴
    CBrush m_textBackground;
    bool m_updatingScroll = false;
};
