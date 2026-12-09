#include "ImageProc/Histogram.h"
#include "ImageProc/Filter.h"
#include "ImageProc/Parallel.h"

#include <cmath>

namespace ImageProc
{
    namespace
    {
        void CountRows(const ImageView& view, const Rect& r, int rowBegin, int rowEnd, Histogram& h)
        {
            for (int y = rowBegin; y < rowEnd; ++y)
            {
                const uint32_t* row = view.Row(y);
                for (int x = r.x; x < r.x + r.width; ++x)
                {
                    const uint32_t p = row[x];
                    if (IsFullyTransparent(p))
                        continue;
                    ++h.red[(p >> 16) & 0xFF];
                    ++h.green[(p >> 8) & 0xFF];
                    ++h.blue[p & 0xFF];
                    ++h.gray[Luma(p)];
                    ++h.count;
                }
            }
        }
    }

    Histogram ComputeHistogram(const ImageView& view, const Rect& roi, int threads)
    {
        const Rect r = ClipRect(roi, view.width, view.height);
        const int n = EffectiveThreadCount(threads, static_cast<long long>(r.width) * r.height, r.height);
        if (n <= 1)
        {
            Histogram h;
            CountRows(view, r, r.y, r.y + r.height, h);
            return h;
        }

        // 묶음마다 자기 히스토그램을 따로 센다
        std::vector<Histogram> partial(static_cast<size_t>(n));
        ParallelRows(r.y, r.y + r.height, n, [&](int band, int rowBegin, int rowEnd) {
            CountRows(view, r, rowBegin, rowEnd, partial[static_cast<size_t>(band)]);
        });

        Histogram total;
        for (const Histogram& h : partial)
        {
            for (int i = 0; i < 256; ++i)
            {
                total.gray[i] += h.gray[i];
                total.red[i] += h.red[i];
                total.green[i] += h.green[i];
                total.blue[i] += h.blue[i];
            }
            total.count += h.count;
        }
        return total;
    }

    HistogramStats ComputeStats(const Bins& bins)
    {
        HistogramStats stats;
        double sum = 0;
        double sumSq = 0;
        for (int i = 0; i < 256; ++i)
        {
            stats.count += bins[i];
            sum += static_cast<double>(i) * static_cast<double>(bins[i]);
            sumSq += static_cast<double>(i) * i * static_cast<double>(bins[i]);
        }
        if (stats.count == 0)
            return stats;

        const double n = static_cast<double>(stats.count);
        stats.mean = sum / n;
        stats.stddev = std::sqrt((std::max)(0.0, sumSq / n - stats.mean * stats.mean));
        stats.min = 0;
        while (bins[stats.min] == 0)
            ++stats.min;
        stats.max = 255;
        while (bins[stats.max] == 0)
            --stats.max;
        const uint64_t half = (stats.count + 1) / 2;
        uint64_t cumulative = 0;
        for (int i = 0; i < 256; ++i)
        {
            cumulative += bins[i];
            if (cumulative >= half)
            {
                stats.median = i;
                break;
            }
        }
        return stats;
    }

    int OtsuThreshold(const Bins& bins)
    {
        uint64_t total = 0;
        double sumAll = 0;
        for (int i = 0; i < 256; ++i)
        {
            total += bins[i];
            sumAll += static_cast<double>(i) * static_cast<double>(bins[i]);
        }
        if (total == 0)
            return 128;

        // 클래스 간 분산 σ² = w0·w1·(μ0 − μ1)². w0는 T 이하의 픽셀 수.
        double best = -1;
        int bestFirst = 0;
        int bestLast = 0;
        uint64_t w0 = 0;
        double sum0 = 0;
        for (int t = 0; t < 256; ++t)
        {
            w0 += bins[t];
            sum0 += static_cast<double>(t) * static_cast<double>(bins[t]);
            if (w0 == 0)
                continue;
            const uint64_t w1 = total - w0;
            if (w1 == 0)
                break;
            const double mean0 = sum0 / static_cast<double>(w0);
            const double mean1 = (sumAll - sum0) / static_cast<double>(w1);
            const double between = static_cast<double>(w0) * static_cast<double>(w1) * (mean0 - mean1) * (mean0 - mean1);
            if (between > best * (1 + 1e-12))
            {
                best = between;
                bestFirst = t;
                bestLast = t;
            }
            else if (between >= best * (1 - 1e-12))
            {
                bestLast = t; // 같은 최대값이 이어지는 구간
            }
        }
        if (best < 0)
        {
            // 한 가지 값뿐
            for (int i = 0; i < 256; ++i)
            {
                if (bins[i] != 0)
                    return i;
            }
        }
        return (bestFirst + bestLast) / 2;
    }
}
