#include "pch.h"
#include "Tools/TextTool.h"

void CTextTool::OnBegin(ToolContext& ctx, CPoint pt)
{
    m_active = ctx.button == MouseButton::Left && !ctx.finishText();
    m_anchor = pt;
}

void CTextTool::OnDrag(ToolContext& /*ctx*/, CPoint /*pt*/)
{
}

void CTextTool::OnEnd(ToolContext& ctx, CPoint pt)
{
    if (!m_active)
        return;
    m_active = false;

    CRect box(m_anchor, pt);
    box.NormalizeRect();
    // 클릭만 했거나 너무 작게 끌었으면 기본 크기로 연다. (높이는 입력하면서 늘어난다)
    if (box.Width() < 16)
        box.right = box.left + 240;
    if (box.Height() < 16)
        box.bottom = box.top + 1;
    ctx.beginText(box);
}
