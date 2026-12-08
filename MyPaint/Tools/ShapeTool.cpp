#include "pch.h"
#include "Tools/ShapeTool.h"

void CShapeTool::OnBegin(ToolContext& ctx, CPoint pt)
{
    m_start = pt;
    m_lastBounds.SetRectEmpty();
    Draw(ctx, pt);
}

void CShapeTool::OnDrag(ToolContext& ctx, CPoint pt)
{
    Draw(ctx, pt);
}

void CShapeTool::OnEnd(ToolContext& ctx, CPoint pt)
{
    Draw(ctx, pt);
}

CPoint CShapeTool::Constrain(CPoint end) const
{
    const int dx = end.x - m_start.x;
    const int dy = end.y - m_start.y;
    const int adx = std::abs(dx);
    const int ady = std::abs(dy);
    const int sx = dx < 0 ? -1 : 1;
    const int sy = dy < 0 ? -1 : 1;

    if (m_kind == ShapeKind::Line)
    {
        // tan(22.5°) ≈ 0.414 → 2.414배를 기준으로 수평/수직/대각선을 고른다.
        if (adx * 1000 > ady * 2414)
            return CPoint(end.x, m_start.y);
        if (ady * 1000 > adx * 2414)
            return CPoint(m_start.x, end.y);
    }

    const int d = (std::max)(adx, ady);
    return CPoint(m_start.x + sx * d, m_start.y + sy * d);
}

void CShapeTool::Draw(ToolContext& ctx, CPoint end)
{
    if (!m_lastBounds.IsRectEmpty())
        ctx.restoreCanvas(m_lastBounds);

    if (ctx.shiftDown)
        end = Constrain(end);

    const int width = ctx.settings.lineWidth;
    CDC* dc = ctx.CanvasDC();

    const DWORD style = PS_GEOMETRIC | PS_SOLID
        | (m_kind == ShapeKind::Rectangle ? (PS_ENDCAP_SQUARE | PS_JOIN_MITER) : (PS_ENDCAP_ROUND | PS_JOIN_ROUND));
    LOGBRUSH lb{ BS_SOLID, ctx.ActiveColor(), 0 };
    CPen pen(style, width, &lb);
    CPen* oldPen = dc->SelectObject(&pen);
    CGdiObject* oldBrush = dc->SelectStockObject(NULL_BRUSH);

    CRect r(m_start, end);
    r.NormalizeRect();
    switch (m_kind)
    {
    case ShapeKind::Line:
        dc->MoveTo(m_start);
        dc->LineTo(end);
        break;
    case ShapeKind::Rectangle:
        dc->Rectangle(r.left, r.top, r.right + 1, r.bottom + 1);
        break;
    case ShapeKind::Ellipse:
        dc->Ellipse(r.left, r.top, r.right + 1, r.bottom + 1);
        break;
    }

    dc->SelectObject(oldBrush);
    dc->SelectObject(oldPen);

    CRect bounds = r;
    bounds.InflateRect(width / 2 + 3, width / 2 + 3);
    ctx.canvasChanged(bounds);
    m_lastBounds = bounds;
}
