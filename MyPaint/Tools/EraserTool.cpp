#include "pch.h"
#include "Tools/EraserTool.h"
#include "Core/PaintDocument.h"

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
    // 픽셀을 투명하게 만든다. 투명한 곳에는 캔버스 배경이 보이므로 "배경색으로 지우는" 셈이다.
    // (색 2로 칠하면 색 2를 바꿨을 때 지우개가 그 색으로 칠하게 된다.)
    const int size = ctx.settings.EraserSize();
    CDib& canvas = ctx.document.Canvas();

    const int dx = to.x - from.x;
    const int dy = to.y - from.y;
    const int steps = (std::max)(std::abs(dx), std::abs(dy));
    for (int i = 0; i <= steps; ++i)
    {
        const int x = steps == 0 ? from.x : from.x + ::MulDiv(dx, i, steps);
        const int y = steps == 0 ? from.y : from.y + ::MulDiv(dy, i, steps);
        canvas.FillRect(CRect(x - size / 2, y - size / 2, x - size / 2 + size, y - size / 2 + size), Pixel::kTransparent);
    }

    CRect dirty(from, to);
    dirty.NormalizeRect();
    dirty.InflateRect(size / 2 + 1, size / 2 + 1);
    ctx.canvasChanged(dirty);
}
