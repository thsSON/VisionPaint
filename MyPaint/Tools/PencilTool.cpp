#include "pch.h"
#include "Tools/PencilTool.h"

void CPencilTool::OnBegin(ToolContext& ctx, CPoint pt)
{
    m_last = pt;
    DrawDot(ctx, pt);
}

void CPencilTool::OnDrag(ToolContext& ctx, CPoint pt)
{
    if (pt == m_last)
        return;

    DrawSegment(ctx, m_last, pt);
    m_last = pt;
}

void CPencilTool::OnEnd(ToolContext& ctx, CPoint pt)
{
    OnDrag(ctx, pt);
}

void CPencilTool::DrawDot(ToolContext& ctx, CPoint pt)
{
    const int width = ctx.settings.lineWidth;
    const COLORREF color = ctx.ActiveColor();
    CDC* dc = ctx.CanvasDC();

    if (width <= 1)
    {
        dc->SetPixelV(pt, color);
    }
    else
    {
        // NULL_PEN으로 그린 타원은 오른쪽/아래 경계를 1px 덜 칠하므로 +1 한다.
        const int left = pt.x - width / 2;
        const int top = pt.y - width / 2;
        CBrush brush(color);
        CBrush* oldBrush = dc->SelectObject(&brush);
        CGdiObject* oldPen = dc->SelectStockObject(NULL_PEN);
        dc->Ellipse(left, top, left + width + 1, top + width + 1);
        dc->SelectObject(oldPen);
        dc->SelectObject(oldBrush);
    }

    CRect dirty(pt, pt);
    dirty.InflateRect(width / 2 + 2, width / 2 + 2);
    ctx.canvasChanged(dirty);
}

void CPencilTool::DrawSegment(ToolContext& ctx, CPoint from, CPoint to)
{
    const int width = ctx.settings.lineWidth;
    const COLORREF color = ctx.ActiveColor();
    CDC* dc = ctx.CanvasDC();

    if (width <= 1)
    {
        CPen pen(PS_SOLID, 1, color);
        CPen* oldPen = dc->SelectObject(&pen);
        dc->MoveTo(from);
        dc->LineTo(to);
        dc->SelectObject(oldPen);
        dc->SetPixelV(to, color); // LineTo는 끝점을 칠하지 않으므로 직접 찍는다.
    }
    else
    {
        LOGBRUSH lb{ BS_SOLID, color, 0 };
        CPen pen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND, width, &lb);
        CPen* oldPen = dc->SelectObject(&pen);
        dc->MoveTo(from);
        dc->LineTo(to);
        dc->SelectObject(oldPen);
    }

    CRect dirty(from, to);
    dirty.NormalizeRect();
    dirty.InflateRect(width / 2 + 2, width / 2 + 2);
    ctx.canvasChanged(dirty);
}
