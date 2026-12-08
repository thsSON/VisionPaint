#pragma once

#include "Tools/Tool.h"

// 클릭한 지점과 같은 색으로 이어진 영역을 칠한다 (페인트 통).
class CFillTool : public ITool
{
public:
    void OnBegin(ToolContext& ctx, CPoint pt) override;
    void OnDrag(ToolContext& /*ctx*/, CPoint /*pt*/) override {}
    void OnEnd(ToolContext& /*ctx*/, CPoint /*pt*/) override {}
};
