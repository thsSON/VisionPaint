#pragma once

#include "Tools/Tool.h"

enum class ShapeKind
{
    Line,
    Rectangle,
    Ellipse,
};

// 드래그하는 동안 도형을 미리 보여 주고, 버튼을 떼면 확정한다.
// 미리보기는 직전에 그린 영역을 획 시작 전 상태로 되돌린 뒤 다시 그리는 방식이다.
// Shift: 직선은 45° 단위, 사각형/타원은 정사각형/원으로 고정.
class CShapeTool : public ITool
{
public:
    explicit CShapeTool(ShapeKind kind) : m_kind(kind) {}

    void OnBegin(ToolContext& ctx, CPoint pt) override;
    void OnDrag(ToolContext& ctx, CPoint pt) override;
    void OnEnd(ToolContext& ctx, CPoint pt) override;

private:
    void Draw(ToolContext& ctx, CPoint end);
    CPoint Constrain(CPoint end) const;

    ShapeKind m_kind;
    CPoint m_start;
    CRect m_lastBounds;
};
