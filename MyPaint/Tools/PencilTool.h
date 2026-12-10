#pragma once

#include "Tools/Tool.h"

// 연필: 선 두께를 따르는 자유선. GDI로 그려 안티앨리어싱 없이 가장자리가 딱딱하다. (픽셀 단위 작업용)
// 마우스 이벤트 사이를 직선으로 이어 빠르게 움직여도 끊기지 않는다.
class CPencilTool : public ITool
{
public:
    void OnBegin(ToolContext& ctx, CPoint pt) override;
    void OnDrag(ToolContext& ctx, CPoint pt) override;
    void OnEnd(ToolContext& ctx, CPoint pt) override;

private:
    void DrawDot(ToolContext& ctx, CPoint pt);
    void DrawSegment(ToolContext& ctx, CPoint from, CPoint to);

    CPoint m_last;
};
