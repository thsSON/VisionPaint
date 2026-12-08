#pragma once

#include "Tools/Tool.h"

enum class ShapeKind
{
    Line,
    Rectangle,
    Ellipse,
    RoundRect,
    Triangle,      // 이등변 삼각형 (꼭짓점 위)
    RightTriangle, // 직각 삼각형 (직각 왼쪽 아래)
    Diamond,
    Arrow,         // 오른쪽 화살표
};

// 드래그하는 동안 도형을 미리 보여 주고, 버튼을 떼면 확정한다.
// 미리보기는 직전에 그린 영역을 획 시작 전 상태로 되돌린 뒤 다시 그리는 방식이다.
// Shift: 직선은 45° 단위, 나머지 도형은 가로세로 같은 크기로 고정.
// 스타일(윤곽선/채움/둘 다): 왼쪽 버튼은 윤곽선 = 색 1, 채움 = 색 2. 오른쪽 버튼은 반대 (그림판과 같음).
class CShapeTool : public ITool
{
public:
    explicit CShapeTool(ShapeKind kind) : m_kind(kind) {}

    void OnBegin(ToolContext& ctx, CPoint pt) override;
    void OnDrag(ToolContext& ctx, CPoint pt) override;
    void OnEnd(ToolContext& ctx, CPoint pt) override;

private:
    void Draw(ToolContext& ctx, CPoint end);
    // r 안에 들어가는 다각형 꼭짓점 (삼각형, 마름모, 화살표)
    std::vector<CPoint> PolygonPoints(const CRect& r) const;
    CPoint Constrain(CPoint end) const;

    ShapeKind m_kind;
    CPoint m_start;
    CRect m_lastBounds;
};
