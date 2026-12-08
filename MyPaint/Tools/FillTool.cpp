#include "pch.h"
#include "Tools/FillTool.h"
#include "Core/PaintDocument.h"
#include "Utils/FloodFill.h"

void CFillTool::OnBegin(ToolContext& ctx, CPoint pt)
{
    CWaitCursor wait;
    const CRect changed = FloodFill(ctx.document.Canvas(), pt, ctx.ActiveColor());
    if (!changed.IsRectEmpty())
        ctx.canvasChanged(changed);
}
