#include "pch.h"
#include "Utils/FloodFill.h"
#include "Core/Dib.h"

CRect FloodFill(CDib& image, CPoint seed, COLORREF color)
{
    if (!image.IsValid() || !image.Bounds().PtInRect(seed))
        return CRect();

    const int width = image.Width();
    const int height = image.Height();
    auto* pixels = reinterpret_cast<uint32_t*>(image.Bits());
    auto at = [&](int x, int y) -> uint32_t& { return pixels[static_cast<size_t>(y) * width + x]; };

    // 투명도까지 같은 픽셀만 이어진 영역으로 본다. (투명한 빈 곳은 모두 Pixel::kTransparent)
    const uint32_t fill = Pixel::FromColor(color);
    const uint32_t target = at(seed.x, seed.y);
    if (target == fill)
        return CRect();

    auto isTarget = [&](int x, int y) { return at(x, y) == target; };

    CRect bounds(seed.x, seed.y, seed.x + 1, seed.y + 1);
    std::vector<CPoint> stack;
    stack.push_back(seed);

    while (!stack.empty())
    {
        const CPoint p = stack.back();
        stack.pop_back();
        if (!isTarget(p.x, p.y))
            continue;

        // 현재 행에서 좌우로 같은 색이 이어진 구간 [left, right]를 찾아 칠한다.
        int left = p.x;
        while (left > 0 && isTarget(left - 1, p.y))
            --left;
        int right = p.x;
        while (right < width - 1 && isTarget(right + 1, p.y))
            ++right;

        for (int x = left; x <= right; ++x)
            at(x, p.y) = fill;

        bounds.left = (std::min)(bounds.left, static_cast<LONG>(left));
        bounds.right = (std::max)(bounds.right, static_cast<LONG>(right + 1));
        bounds.top = (std::min)(bounds.top, static_cast<LONG>(p.y));
        bounds.bottom = (std::max)(bounds.bottom, static_cast<LONG>(p.y + 1));

        // 위/아래 행에서 이 구간과 맞닿은 각 구간의 시작점만 스택에 넣는다.
        for (const int ny : { p.y - 1, p.y + 1 })
        {
            if (ny < 0 || ny >= height)
                continue;

            bool inRun = false;
            for (int x = left; x <= right; ++x)
            {
                if (isTarget(x, ny))
                {
                    if (!inRun)
                    {
                        stack.push_back(CPoint(x, ny));
                        inRun = true;
                    }
                }
                else
                {
                    inRun = false;
                }
            }
        }
    }
    return bounds;
}
