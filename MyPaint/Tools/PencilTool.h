#pragma once

#include "Tools/Tool.h"

// 1px 자유선. 마우스 이벤트 사이를 직선으로 이어 빠르게 움직여도 끊기지 않는다.
class CPencilTool : public ITool
{
public:
    void OnBegin(ToolContext& ctx, CPoint pt) override;
    void OnDrag(ToolContext& ctx, CPoint pt) override;
    void OnEnd(ToolContext& ctx, CPoint pt) override;

private:
    void DrawSegment(ToolContext& ctx, CPoint from, CPoint to);

    CPoint m_last;
};
