#pragma once

#include "Tools/Tool.h"

// 보조색(색 2)으로 정사각형을 찍으며 지운다. 마우스 경로를 1px 간격으로 따라가 빈틈이 없다.
class CEraserTool : public ITool
{
public:
    void OnBegin(ToolContext& ctx, CPoint pt) override;
    void OnDrag(ToolContext& ctx, CPoint pt) override;
    void OnEnd(ToolContext& ctx, CPoint pt) override;

private:
    void Stamp(ToolContext& ctx, CPoint from, CPoint to);

    CPoint m_last;
};
