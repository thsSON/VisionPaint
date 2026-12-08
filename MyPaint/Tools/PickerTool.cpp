#include "pch.h"
#include "Tools/PickerTool.h"
#include "Core/PaintDocument.h"

void CPickerTool::OnBegin(ToolContext& ctx, CPoint pt)
{
    Pick(ctx, pt);
}

void CPickerTool::OnDrag(ToolContext& ctx, CPoint pt)
{
    Pick(ctx, pt);
}

void CPickerTool::OnEnd(ToolContext& ctx, CPoint pt)
{
    Pick(ctx, pt);
    ctx.colorPicked();
}

void CPickerTool::Pick(ToolContext& ctx, CPoint pt)
{
    // 투명한 곳에서는 그 자리에 보이는 배경색을 집는다.
    const COLORREF color = ctx.document.VisibleColorAt(pt);
    if (color == CLR_INVALID)
        return; // 캔버스 밖

    if (ctx.button == MouseButton::Left)
        ctx.settings.primaryColor = color;
    else
        ctx.settings.secondaryColor = color;
}
