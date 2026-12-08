#pragma once

#include "Tools/Tool.h"

// 선 두께만큼 둥근 끝으로 그리는 자유선.
class CBrushTool : public ITool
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
