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

std::vector<CPoint> CShapeTool::PolygonPoints(const CRect& r) const
{
    const int cx = (r.left + r.right) / 2;
    const int cy = (r.top + r.bottom) / 2;
    switch (m_kind)
    {
    case ShapeKind::Triangle:
        return { CPoint(cx, r.top), CPoint(r.right, r.bottom), CPoint(r.left, r.bottom) };
    case ShapeKind::RightTriangle:
        return { CPoint(r.left, r.top), CPoint(r.right, r.bottom), CPoint(r.left, r.bottom) };
    case ShapeKind::Diamond:
        return { CPoint(cx, r.top), CPoint(r.right, cy), CPoint(cx, r.bottom), CPoint(r.left, cy) };
    case ShapeKind::Arrow:
    {
        // 몸통은 높이의 절반, 머리 길이는 높이와 너비의 절반 중 작은 값
        const int quarter = r.Height() / 4;
        const int head = (std::min)(r.Width() / 2, r.Height());
        const int neck = r.right - head;
        return { CPoint(r.left, r.top + quarter), CPoint(neck, r.top + quarter), CPoint(neck, r.top),
                 CPoint(r.right, cy),
                 CPoint(neck, r.bottom), CPoint(neck, r.bottom - quarter), CPoint(r.left, r.bottom - quarter) };
    }
    default:
        return {};
    }
}

void CShapeTool::Draw(ToolContext& ctx, CPoint end)
{
    if (!m_lastBounds.IsRectEmpty())
        ctx.restoreCanvas(m_lastBounds);

    if (ctx.shiftDown)
        end = Constrain(end);

    const int width = ctx.settings.lineWidth;
    const ShapeStyle style = m_kind == ShapeKind::Line ? ShapeStyle::Outline : ctx.settings.shapeStyle;
    const bool outline = style != ShapeStyle::Fill;
    const bool fill = style != ShapeStyle::Outline;
    const COLORREF outlineColor = ctx.ActiveColor();
    const COLORREF fillColor = ctx.button == MouseButton::Left ? ctx.settings.secondaryColor : ctx.settings.primaryColor;
    CDC* dc = ctx.CanvasDC();

    // 사각형은 모서리를 각지게, 나머지는 둥글게 잇는다. (뾰족한 꼭짓점이 영역 밖으로 길게 나가지 않도록)
    const DWORD penStyle = PS_GEOMETRIC | PS_SOLID
        | (m_kind == ShapeKind::Rectangle ? (PS_ENDCAP_SQUARE | PS_JOIN_MITER) : (PS_ENDCAP_ROUND | PS_JOIN_ROUND));
    LOGBRUSH lb{ BS_SOLID, outlineColor, 0 };
    CPen pen(penStyle, width, &lb);
    CBrush brush(fillColor);
    CPen* oldPen = outline ? dc->SelectObject(&pen) : static_cast<CPen*>(dc->SelectStockObject(NULL_PEN));
    CGdiObject* oldBrush = fill ? static_cast<CGdiObject*>(dc->SelectObject(&brush)) : dc->SelectStockObject(NULL_BRUSH);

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
    case ShapeKind::RoundRect:
    {
        const int corner = (std::max)(2, (std::min)(r.Width(), r.Height()) / 3);
        dc->RoundRect(r.left, r.top, r.right + 1, r.bottom + 1, corner, corner);
        break;
    }
    case ShapeKind::Triangle:
    case ShapeKind::RightTriangle:
    case ShapeKind::Diamond:
    case ShapeKind::Arrow:
    {
        const std::vector<CPoint> points = PolygonPoints(r);
        dc->Polygon(points.data(), static_cast<int>(points.size()));
        break;
    }
    }

    dc->SelectObject(oldBrush);
    dc->SelectObject(oldPen);

    CRect bounds = r;
    bounds.InflateRect(width / 2 + 3, width / 2 + 3);
    ctx.canvasChanged(bounds);
    m_lastBounds = bounds;
}
