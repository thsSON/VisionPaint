#include "ImageProc/Convolution.h"
#include "ImageProc/FilterRegistry.h"

namespace ImageProc
{
    namespace
    {
        // 반올림 나눗셈 (d > 0). 음수도 0에서 먼 쪽으로 반올림한다.
        inline int64_t DivRound(int64_t n, int64_t d)
        {
            return n >= 0 ? (n + d / 2) / d : -((-n + d / 2) / d);
        }

        inline uint32_t Clamp255(int64_t v)
        {
            return static_cast<uint32_t>(v < 0 ? 0 : (v > 255 ? 255 : v));
        }

        inline int Channel(uint32_t p, int shift)
        {
            return static_cast<int>((p >> shift) & 0xFF);
        }

        inline int Opacity(uint32_t p)
        {
            return 255 - static_cast<int>(p >> 24);
        }

        // 한 행의 [x0, x1)을 처리한다. 이미지 왼쪽/오른쪽 끝 픽셀만 따로 처리해 안쪽 루프에는 분기가 없다.
        // fn(x, 왼쪽 이웃 x, 오른쪽 이웃 x)
        template <typename PixelFn>
        void ForEachX(int width, int x0, int x1, PixelFn fn)
        {
            int x = x0;
            if (x == 0 && x < x1)
            {
                fn(0, 0, (std::min)(1, width - 1));
                x = 1;
            }
            const int inner = (std::min)(x1, width - 1);
            for (; x < inner; ++x)
                fn(x, x - 1, x + 1);
            for (; x < x1; ++x) // 오른쪽 끝 (x = width − 1)
                fn(x, (std::max)(0, x - 1), (std::min)(width - 1, x + 1));
        }
    }

    Convolution3x3Filter::Convolution3x3Filter(const char* name, const wchar_t* displayName, const Kernel3x3& kernel)
        : m_name(name), m_displayName(displayName), m_kernel(kernel)
    {
        int sum = 0;
        for (int k : kernel.k)
            sum += k;
        m_normalized = sum == kernel.divisor;
    }

    void Convolution3x3Filter::Prepare(const ImageView& src, const Rect& roi)
    {
        // roi와 한 칸 바깥 이웃까지 모두 불투명하면 빠른 경로
        const Rect r = ClipRect(Rect{ roi.x - 1, roi.y - 1, roi.width + 2, roi.height + 2 }, src.width, src.height);
        m_opaque = true;
        for (int y = r.y; y < r.y + r.height && m_opaque; ++y)
        {
            const uint32_t* row = src.Row(y);
            for (int x = r.x; x < r.x + r.width; ++x)
            {
                if ((row[x] >> 24) != 0)
                {
                    m_opaque = false;
                    break;
                }
            }
        }
    }

    void Convolution3x3Filter::ApplyRows(const ImageView& src, const ImageView& dst, const Rect& roi,
                                         int rowBegin, int rowEnd) const
    {
        const int* k = m_kernel.k;
        const int64_t divisor = m_kernel.divisor;
        const int offset = m_kernel.offset;
        const int width = src.width;

        for (int y = rowBegin; y < rowEnd; ++y)
        {
            // 위/아래 행은 경계에서 복제 (행 포인터를 고르는 것으로 끝나므로 픽셀 루프에는 분기가 없다)
            const uint32_t* a = src.Row((std::max)(0, y - 1));
            const uint32_t* m = src.Row(y);
            const uint32_t* b = src.Row((std::min)(src.height - 1, y + 1));
            uint32_t* out = dst.Row(y);

            if (m_opaque)
            {
                ForEachX(width, roi.x, roi.x + roi.width, [&](int x, int xl, int xr) {
                    const uint32_t p[9] = { a[xl], a[x], a[xr], m[xl], m[x], m[xr], b[xl], b[x], b[xr] };
                    uint32_t result = 0;
                    for (int shift = 0; shift <= 16; shift += 8)
                    {
                        int sum = 0;
                        for (int i = 0; i < 9; ++i)
                            sum += k[i] * Channel(p[i], shift);
                        result |= Clamp255(DivRound(sum, divisor) + offset) << shift;
                    }
                    out[x] = result; // 투명도 0 (불투명)
                });
            }
            else if (m_normalized)
            {
                // 투명도 가중 평균: 색 = Σ k·a·c / Σ k·a, 투명도 = Σ k·a / divisor
                ForEachX(width, roi.x, roi.x + roi.width, [&](int x, int xl, int xr) {
                    const uint32_t p[9] = { a[xl], a[x], a[xr], m[xl], m[x], m[xr], b[xl], b[x], b[xr] };
                    int64_t sumA = 0;
                    int64_t sum[3] = { 0, 0, 0 };
                    for (int i = 0; i < 9; ++i)
                    {
                        const int64_t w = static_cast<int64_t>(k[i]) * Opacity(p[i]);
                        sumA += w;
                        sum[0] += w * Channel(p[i], 0);
                        sum[1] += w * Channel(p[i], 8);
                        sum[2] += w * Channel(p[i], 16);
                    }
                    const uint32_t alpha = Clamp255(DivRound(sumA, divisor));
                    if (alpha == 0 || sumA <= 0)
                    {
                        out[x] = kTransparentPixel;
                        return;
                    }
                    out[x] = ((255 - alpha) << 24) | (Clamp255(DivRound(sum[2], sumA) + offset) << 16)
                        | (Clamp255(DivRound(sum[1], sumA) + offset) << 8) | Clamp255(DivRound(sum[0], sumA) + offset);
                });
            }
            else
            {
                // 투명한 이웃은 가운데 픽셀로 대신한다. 투명도는 가운데 픽셀 것을 유지.
                ForEachX(width, roi.x, roi.x + roi.width, [&](int x, int xl, int xr) {
                    const uint32_t center = m[x];
                    if (IsFullyTransparent(center))
                    {
                        out[x] = center;
                        return;
                    }
                    uint32_t p[9] = { a[xl], a[x], a[xr], m[xl], center, m[xr], b[xl], b[x], b[xr] };
                    for (uint32_t& q : p)
                    {
                        if (IsFullyTransparent(q))
                            q = center;
                    }
                    uint32_t result = center & 0xFF000000u;
                    for (int shift = 0; shift <= 16; shift += 8)
                    {
                        int sum = 0;
                        for (int i = 0; i < 9; ++i)
                            sum += k[i] * Channel(p[i], shift);
                        result |= Clamp255(DivRound(sum, divisor) + offset) << shift;
                    }
                    out[x] = result;
                });
            }
        }
    }
}

// [비전] ▶ 필터 (3×3) 하위 메뉴
REGISTER_FILTER(100, L"필터 (3×3)", [] {
    return std::make_unique<ImageProc::Convolution3x3Filter>("blur", L"흐리게 (Box 3×3)", ImageProc::Kernels::kBoxBlur);
})
REGISTER_FILTER(110, L"필터 (3×3)", [] {
    return std::make_unique<ImageProc::Convolution3x3Filter>("gaussian", L"가우시안 블러 (3×3)", ImageProc::Kernels::kGaussian);
})
REGISTER_FILTER(120, L"필터 (3×3)", [] {
    return std::make_unique<ImageProc::Convolution3x3Filter>("sharpen", L"선명하게 (Sharpen 3×3)", ImageProc::Kernels::kSharpen);
})
