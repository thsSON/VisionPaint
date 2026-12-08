#pragma once

#include "Tools/Tool.h"

class CPaintDocument;

// 캔버스를 표시하고 마우스 입력을 현재 도구에 전달하는 자식 창.
// 화면(클라이언트) 좌표 ↔ 캔버스 좌표 변환은 이 클래스에서만 한다. (M3에서 스크롤/줌 추가)
class CCanvasView : public CWnd
{
public:
    BOOL Create(CWnd* parent, UINT id);

    void SetDocument(CPaintDocument* document) { m_document = document; }
    void SetTool(ITool* tool) { m_tool = tool; }
    void SetToolSettings(const ToolSettings* settings) { m_settings = settings; }

    // 문서를 새로 만들거나 열었을 때 호출한다. 진행 중인 그리기를 멈추고 다시 그린다.
    void OnDocumentReset();

    CPoint ClientToCanvas(CPoint pt) const;
    CRect CanvasToClient(const CRect& rect) const;

    // 커서가 움직일 때: (캔버스 안인지, 캔버스 좌표)
    std::function<void(bool, CPoint)> onCursorMoved;
    // 도구가 캔버스를 바꿨을 때
    std::function<void()> onCanvasChanged;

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
    ToolContext MakeContext();
    void InvalidateCanvasRect(const CRect& canvasRect);

    void BeginStroke(MouseButton button, CPoint clientPt);
    void EndStroke(CPoint clientPt);

    CPaintDocument* m_document = nullptr;
    ITool* m_tool = nullptr;
    const ToolSettings* m_settings = nullptr;

    bool m_stroking = false;
    MouseButton m_strokeButton = MouseButton::Left;
    bool m_trackingLeave = false;
};
