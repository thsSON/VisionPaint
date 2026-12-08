#include "pch.h"
#include "Tools/PencilTool.h"
#include "Core/PaintDocument.h"

void CPencilTool::OnBegin(ToolContext& ctx, CPoint pt)
{
    m_last = pt;
    DrawSegment(ctx, pt, pt);
}

void CPencilTool::OnDrag(ToolContext& ctx, CPoint pt)
{
    if (pt == m_last)
        return;

    DrawSegment(ctx, m_last, pt);
    m_last = pt;
}

bool CPencilTool::OnEnd(ToolContext& ctx, CPoint pt)
{
    OnDrag(ctx, pt);
    return true;
}

void CPencilTool::DrawSegment(ToolContext& ctx, CPoint from, CPoint to)
{
    const COLORREF color = ctx.ActiveColor();
    CDC* dc = CDC::FromHandle(ctx.document.Canvas().GetDC());

    CPen pen(PS_SOLID, 1, color);
    CPen* oldPen = dc->SelectObject(&pen);
    dc->MoveTo(from);
    dc->LineTo(to);
    dc->SelectObject(oldPen);

    // LineTo는 끝점을 칠하지 않으므로 직접 찍는다.
    dc->SetPixelV(to, color);

    CRect dirty(from, to);
    dirty.NormalizeRect();
    dirty.InflateRect(1, 1);
    ctx.invalidateCanvas(dirty);
}
