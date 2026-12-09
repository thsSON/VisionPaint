#pragma once

// 히스토그램과 Otsu 자동 임계값.

#include "ImageProc/ImageView.h"

#include <array>

namespace ImageProc
{
    using Bins = std::array<uint64_t, 256>;

    struct Histogram
    {
        Bins gray{}; // BT.601 휘도 (Luma)
        Bins red{};
        Bins green{};
        Bins blue{};
        uint64_t count = 0; // 센 픽셀 수 (완전히 투명한 픽셀은 세지 않는다)
    };

    struct HistogramStats
    {
        uint64_t count = 0;
        int min = 0;
        int max = 0;
        double mean = 0;
        double stddev = 0; // 모표준편차
        int median = 0;    // 누적 개수가 절반 이상이 되는 가장 작은 값
    };

    // roi(이미지 안으로 잘림) 안의 픽셀을 센다.
    // threads > 1이면 스레드마다 지역 히스토그램을 센 뒤 합친다 (같은 칸에 동시에 쓰지 않음).
    Histogram ComputeHistogram(const ImageView& view, const Rect& roi, int threads = 1);

    // Otsu: 두 무리(어두운 쪽 ≤ T < 밝은 쪽)의 클래스 간 분산이 가장 큰 T (0~255).
    // 최대가 여러 T에서 같으면(두 무리 사이가 비어 있으면) 그 구간의 가운데를 고른다.
    // 픽셀이 없거나 한 가지 값뿐이면 그 값(없으면 128)을 돌려준다.
    int OtsuThreshold(const Bins& bins);

    // 픽셀이 없으면 모두 0
    HistogramStats ComputeStats(const Bins& bins);
}
