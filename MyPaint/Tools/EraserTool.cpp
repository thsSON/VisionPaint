#include "pch.h"
#include "Tools/EraserTool.h"

void CEraserTool::OnBegin(ToolContext& ctx, CPoint pt)
{
    m_last = pt;
    Stamp(ctx, pt, pt);
}

void CEraserTool::OnDrag(ToolContext& ctx, CPoint pt)
{
    if (pt == m_last)
        return;

    Stamp(ctx, m_last, pt);
    m_last = pt;
}

void CEraserTool::OnEnd(ToolContext& ctx, CPoint pt)
{
    OnDrag(ctx, pt);
}

void CEraserTool::Stamp(ToolContext& ctx, CPoint from, CPoint to)
{
    const int size = ctx.settings.EraserSize();
    const COLORREF color = ctx.settings.secondaryColor;
    CDC* dc = ctx.CanvasDC();

    const int dx = to.x - from.x;
    const int dy = to.y - from.y;
    const int steps = (std::max)(std::abs(dx), std::abs(dy));
    for (int i = 0; i <= steps; ++i)
    {
        const int x = steps == 0 ? from.x : from.x + ::MulDiv(dx, i, steps);
        const int y = steps == 0 ? from.y : from.y + ::MulDiv(dy, i, steps);
        dc->FillSolidRect(x - size / 2, y - size / 2, size, size, color);
    }

    CRect dirty(from, to);
    dirty.NormalizeRect();
    dirty.InflateRect(size / 2 + 1, size / 2 + 1);
    ctx.canvasChanged(dirty);
}
