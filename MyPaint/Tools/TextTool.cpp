#include "pch.h"
#include "Tools/TextTool.h"

void CTextTool::OnBegin(ToolContext& ctx, CPoint pt)
{
    m_active = ctx.button == MouseButton::Left && !ctx.finishText();
    m_anchor = pt;
}

CRect CTextTool::BoxFor(CPoint pt) const
{
    CRect box(m_anchor, pt);
    box.NormalizeRect();
    return box;
}

void CTextTool::OnDrag(ToolContext& ctx, CPoint pt)
{
    // 끄는 동안 만들어질 글 상자의 테두리를 보여 준다. (선택 도구의 점선과 같은 모양)
    if (m_active)
        ctx.previewFrame(BoxFor(pt));
}

void CTextTool::OnEnd(ToolContext& ctx, CPoint pt)
{
    if (!m_active)
        return;
    m_active = false;
    ctx.previewFrame(CRect());

    CRect box = BoxFor(pt);
    // 클릭만 했거나 너무 작게 끌었으면 기본 크기로 연다. (높이는 입력하면서 늘어난다)
    if (box.Width() < 16)
        box.right = box.left + 240;
    if (box.Height() < 16)
        box.bottom = box.top + 1;
    ctx.beginText(box);
}
