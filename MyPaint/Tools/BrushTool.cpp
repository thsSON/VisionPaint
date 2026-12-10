#include "pch.h"
#include "Tools/BrushTool.h"
#include "Core/PaintDocument.h"

#include <cmath>

void CBrushTool::OnBegin(ToolContext& ctx, CPoint pt)
{
    m_coverage.clear();
    m_last = pt;
    DrawSegment(ctx, pt, pt);
}

void CBrushTool::OnDrag(ToolContext& ctx, CPoint pt)
{
    if (pt == m_last)
        return;

    DrawSegment(ctx, m_last, pt);
    m_last = pt;
}

void CBrushTool::OnEnd(ToolContext& ctx, CPoint pt)
{
    OnDrag(ctx, pt);
    m_coverage.clear();
}

uint8_t& CBrushTool::CoverageAt(int x, int y)
{
    const long long key = (static_cast<long long>(y >> kTileShift) << 32) | static_cast<unsigned>(x >> kTileShift);
    auto it = m_coverage.find(key);
    if (it == m_coverage.end())
        it = m_coverage.emplace(key, Tile{}).first; // Tile{}은 0으로 채워진다
    return it->second[((y & (kTileSize - 1)) << kTileShift) | (x & (kTileSize - 1))];
}

void CBrushTool::DrawSegment(ToolContext& ctx, CPoint from, CPoint to)
{
    CDib& canvas = ctx.document.Canvas();
    ::GdiFlush(); // 앞서 GDI로 그린 내용이 DIB 메모리에 반영된 뒤에 직접 읽고 쓴다

    // 정수 좌표 (x, y)를 픽셀 (x, y)의 중심으로 본다. 반지름 r인 둥근 끝 선분(캡슐)과의 거리 d로
    // 덮는 정도 = clamp(r + 0.5 − d, 0, 1): 경계 한 픽셀 폭에서 0→1로 부드럽게 바뀐다.
    const double radius = (std::max)(1, ctx.settings.lineWidth) / 2.0;
    const int reach = static_cast<int>(std::ceil(radius + 0.5));

    CRect bounds(from, to);
    bounds.NormalizeRect();
    bounds.InflateRect(reach, reach);
    bounds.right += 1;
    bounds.bottom += 1;
    CRect area;
    if (!area.IntersectRect(&bounds, canvas.Bounds()))
        return;

    const double ax = from.x, ay = from.y;
    const double vx = to.x - ax, vy = to.y - ay;
    const double lengthSq = vx * vx + vy * vy;
    const uint32_t color = Pixel::FromColor(ctx.ActiveColor());

    uint8_t* bits = canvas.Bits();
    const int stride = canvas.Stride();
    for (int y = area.top; y < area.bottom; ++y)
    {
        uint32_t* row = reinterpret_cast<uint32_t*>(bits + static_cast<size_t>(y) * stride);
        for (int x = area.left; x < area.right; ++x)
        {
            // 선분 위의 가장 가까운 점까지의 거리
            double t = lengthSq > 0 ? ((x - ax) * vx + (y - ay) * vy) / lengthSq : 0.0;
            t = (std::max)(0.0, (std::min)(1.0, t));
            const double dx = x - (ax + t * vx);
            const double dy = y - (ay + t * vy);
            const double coverage = radius + 0.5 - std::sqrt(dx * dx + dy * dy);
            if (coverage <= 0)
                continue;
            const int target = coverage >= 1 ? 255 : static_cast<int>(coverage * 255 + 0.5);

            uint8_t& done = CoverageAt(x, y);
            if (target <= done)
                continue;

            // 지금 픽셀 = 원본 위에 색을 done만큼 섞은 것. target만큼 섞은 결과가 되려면
            // 남은 (1 − done) 중 b = (target − done) / (255 − done)만큼 더 덮으면 된다.
            const int b = target == 255 ? 255 : ((target - done) * 255 + (255 - done) / 2) / (255 - done);
            const uint32_t top = (static_cast<uint32_t>(255 - b) << 24) | color;
            row[x] = Pixel::Composite(top, row[x]);
            done = static_cast<uint8_t>(target);
        }
    }
    ctx.canvasChanged(area);
}
