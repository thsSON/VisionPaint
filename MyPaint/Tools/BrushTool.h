#pragma once

#include "Tools/Tool.h"

#include <array>
#include <unordered_map>

// 브러시: 선 두께만큼 둥근 끝으로 그리는 안티앨리어싱 자유선. 가장자리가 부드럽다.
//
// 픽셀마다 "선분까지의 거리"로 덮는 정도(0~255)를 구해 색을 섞는다. 한 획 안에서 선분이 겹치는 이음매가
// 두 번 섞여 진해지지 않도록, 획 동안 픽셀마다 지금까지의 덮는 정도를 기억하고 더 커질 때만 그 차이만큼 섞는다.
class CBrushTool : public ITool
{
public:
    void OnBegin(ToolContext& ctx, CPoint pt) override;
    void OnDrag(ToolContext& ctx, CPoint pt) override;
    void OnEnd(ToolContext& ctx, CPoint pt) override;

private:
    void DrawSegment(ToolContext& ctx, CPoint from, CPoint to);
    uint8_t& CoverageAt(int x, int y);

    static constexpr int kTileShift = 6; // 64×64 칸 단위로 필요한 곳만 기억한다
    static constexpr int kTileSize = 1 << kTileShift;
    using Tile = std::array<uint8_t, kTileSize * kTileSize>;

    std::unordered_map<long long, Tile> m_coverage;
    CPoint m_last;
};
