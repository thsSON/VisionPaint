#include "pch.h"
#include "Tools/SelectTool.h"
#include "Core/PaintDocument.h"
#include "Core/Selection.h"

void CSelectTool::OnBegin(ToolContext& ctx, CPoint pt)
{
    m_mode = Mode::None;
    if (ctx.button != MouseButton::Left)
        return;

    CSelection& selection = ctx.selection;
    if (selection.IsActive() && selection.Rect().PtInRect(pt))
    {
        selection.Lift(ctx.document);
        m_mode = Mode::Move;
        m_anchor = pt - selection.Rect().TopLeft();
        ctx.selectionChanged();
        return;
    }

    if (selection.IsActive())
    {
        if (selection.Drop(ctx.document))
            ctx.documentChanged();
        ctx.selectionChanged();
    }
    m_mode = Mode::Marquee;
    m_anchor = pt;
}

void CSelectTool::OnDrag(ToolContext& ctx, CPoint pt)
{
    CSelection& selection = ctx.selection;
    switch (m_mode)
    {
    case Mode::Move:
        selection.MoveTo(CPoint(pt - m_anchor));
        break;
    case Mode::Marquee:
    {
        // 시작점과 현재 점을 모두 포함하는 사각형을 캔버스 안으로 자른다.
        CRect rect((std::min)(m_anchor.x, pt.x), (std::min)(m_anchor.y, pt.y),
                   (std::max)(m_anchor.x, pt.x) + 1, (std::max)(m_anchor.y, pt.y) + 1);
        CRect clipped;
        clipped.IntersectRect(&rect, ctx.document.Canvas().Bounds());
        selection.SetRect(m_anchor == pt ? CRect() : clipped); // 클릭만 하면 선택 해제
        break;
    }
    case Mode::None:
        return;
    }
    ctx.selectionChanged();
}

void CSelectTool::OnEnd(ToolContext& ctx, CPoint pt)
{
    OnDrag(ctx, pt);
    m_mode = Mode::None;
}
