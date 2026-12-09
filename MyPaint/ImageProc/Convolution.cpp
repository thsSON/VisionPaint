#include "ImageProc/Convolution.h"
#include "ImageProc/FilterRegistry.h"

#include <cmath>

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

        // 32비트 반올림 나눗셈 (빠른 경로용. 3×3 합은 int 범위 안이다)
        inline int DivRound32(int n, int d)
        {
            return n >= 0 ? (n + d / 2) / d : -((-n + d / 2) / d);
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
        SetKernel(kernel);
    }

    void Convolution3x3Filter::SetKernel(const Kernel3x3& kernel)
    {
        m_kernel = kernel;
        if (m_kernel.divisor <= 0)
            m_kernel.divisor = 1;
        int sum = 0;
        for (int k : m_kernel.k)
            sum += k;
        m_normalized = sum == m_kernel.divisor;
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

    void Convolution3x3Filter::ApplyRowsOpaque(const ImageView& src, const ImageView& dst, const Rect& roi,
                                               int rowBegin, int rowEnd) const
    {
        const int n = roi.width;
        const size_t stride = static_cast<size_t>(n) + 2; // 왼쪽·오른쪽 이웃 한 칸씩
        // [행 3개][채널 3개] 평면 버퍼 + 채널별 합계
        std::vector<float> planes(9 * stride);
        std::vector<float> sums(3 * static_cast<size_t>(n));
        float* rows[3][3];
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c)
                rows[r][c] = planes.data() + (static_cast<size_t>(r) * 3 + c) * stride;

        // src 행 y를 [x0 − 1, x1] 범위로 풀어 넣는다 (이미지 밖은 가장자리 복제)
        auto load = [&](int y, float* const* channels) {
            const uint32_t* row = src.Row((std::max)(0, (std::min)(src.height - 1, y)));
            for (int i = 0; i < n + 2; ++i)
            {
                const int x = (std::max)(0, (std::min)(src.width - 1, roi.x - 1 + i));
                const uint32_t p = row[x];
                channels[0][i] = static_cast<float>(p & 0xFF);
                channels[1][i] = static_cast<float>((p >> 8) & 0xFF);
                channels[2][i] = static_cast<float>((p >> 16) & 0xFF);
            }
        };

        float k[9];
        for (int i = 0; i < 9; ++i)
            k[i] = static_cast<float>(m_kernel.k[i]);
        const int divisor = m_kernel.divisor;
        const int offset = m_kernel.offset;

        load(rowBegin - 1, rows[0]);
        load(rowBegin, rows[1]);
        for (int y = rowBegin; y < rowEnd; ++y)
        {
            load(y + 1, rows[2]);
            for (int c = 0; c < 3; ++c)
            {
                const float* a = rows[0][c];
                const float* m = rows[1][c];
                const float* b = rows[2][c];
                float* s = sums.data() + static_cast<size_t>(c) * n;
                for (int i = 0; i < n; ++i)
                {
                    s[i] = k[0] * a[i] + k[1] * a[i + 1] + k[2] * a[i + 2]
                         + k[3] * m[i] + k[4] * m[i + 1] + k[5] * m[i + 2]
                         + k[6] * b[i] + k[7] * b[i + 1] + k[8] * b[i + 2];
                }
            }

            uint32_t* out = dst.Row(y) + roi.x;
            const float* sb = sums.data();
            const float* sg = sb + n;
            const float* sr = sg + n;
            if (divisor == 1)
            {
                for (int i = 0; i < n; ++i)
                {
                    out[i] = (Clamp255(static_cast<int64_t>(sr[i]) + offset) << 16)
                        | (Clamp255(static_cast<int64_t>(sg[i]) + offset) << 8) | Clamp255(static_cast<int64_t>(sb[i]) + offset);
                }
            }
            else
            {
                for (int i = 0; i < n; ++i)
                {
                    out[i] = (Clamp255(DivRound32(static_cast<int>(sr[i]), divisor) + offset) << 16)
                        | (Clamp255(DivRound32(static_cast<int>(sg[i]), divisor) + offset) << 8)
                        | Clamp255(DivRound32(static_cast<int>(sb[i]), divisor) + offset); // 투명도 0 (불투명)
                }
            }

            // 행을 한 칸씩 올린다 (가운데 → 위, 아래 → 가운데). 포인터만 바꾼다.
            for (int c = 0; c < 3; ++c)
            {
                float* top = rows[0][c];
                rows[0][c] = rows[1][c];
                rows[1][c] = rows[2][c];
                rows[2][c] = top;
            }
        }
    }

    void Convolution3x3Filter::ApplyRows(const ImageView& src, const ImageView& dst, const Rect& roi,
                                         int rowBegin, int rowEnd) const
    {
        if (m_opaque)
        {
            ApplyRowsOpaque(src, dst, roi, rowBegin, rowEnd);
            return;
        }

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

            if (m_normalized)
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

namespace ImageProc
{
    // ---------------------------------------------------------------------------
    // 사용자 정의 커널

    CustomKernelFilter::CustomKernelFilter()
        : Convolution3x3Filter("custom", L"사용자 정의 커널 (3×3)", Kernels::kIdentity)
    {
        const wchar_t* positions[9] = { L"왼쪽 위", L"위", L"오른쪽 위", L"왼쪽", L"가운데", L"오른쪽",
                                        L"왼쪽 아래", L"아래", L"오른쪽 아래" };
        for (int i = 0; i < 9; ++i)
        {
            AddParam(ParamSpec{ "k" + std::to_string(i + 1), std::wstring(L"계수 ") + positions[i], -32, 32,
                                Kernels::kIdentity.k[i] });
        }
        AddParam(ParamSpec{ "div", L"나눗수 (0 = 자동)", 0, 1024, 0 });
        AddParam(ParamSpec{ "offset", L"오프셋", -255, 255, 0 });
    }

    Kernel3x3 CustomKernelFilter::BuildKernel() const
    {
        Kernel3x3 kernel{};
        int sum = 0;
        for (size_t i = 0; i < 9; ++i)
        {
            kernel.k[i] = Value(i);
            sum += kernel.k[i];
        }
        const int divisor = Value(9);
        kernel.divisor = divisor > 0 ? divisor : (sum > 0 ? sum : 1);
        kernel.offset = Value(10);
        return kernel;
    }

    void CustomKernelFilter::Prepare(const ImageView& src, const Rect& roi)
    {
        SetKernel(BuildKernel());
        Convolution3x3Filter::Prepare(src, roi);
    }

    std::string CustomKernelFilter::AutoInfo() const
    {
        return Value(9) == 0 ? "div=" + std::to_string(BuildKernel().divisor) : std::string();
    }

    // ---------------------------------------------------------------------------
    // 에지 검출

    const char* EdgeFilter::Name() const
    {
        return m_kind == Kind::Sobel ? "sobel" : "laplacian";
    }

    std::wstring EdgeFilter::DisplayName() const
    {
        return m_kind == Kind::Sobel ? L"에지 검출 (Sobel)" : L"에지 검출 (Laplacian)";
    }

    void EdgeFilter::ApplyRows(const ImageView& src, const ImageView& dst, const Rect& roi,
                               int rowBegin, int rowEnd) const
    {
        const int width = src.width;
        for (int y = rowBegin; y < rowEnd; ++y)
        {
            const uint32_t* a = src.Row((std::max)(0, y - 1));
            const uint32_t* m = src.Row(y);
            const uint32_t* b = src.Row((std::min)(src.height - 1, y + 1));
            uint32_t* out = dst.Row(y);
            ForEachX(width, roi.x, roi.x + roi.width, [&](int x, int xl, int xr) {
                const uint32_t center = m[x];
                if (IsFullyTransparent(center))
                {
                    out[x] = center;
                    return;
                }
                const uint32_t p[9] = { a[xl], a[x], a[xr], m[xl], center, m[xr], b[xl], b[x], b[xr] };
                int l[9];
                const int lc = Luma(center);
                for (int i = 0; i < 9; ++i)
                    l[i] = IsFullyTransparent(p[i]) ? lc : Luma(p[i]);

                int value;
                if (m_kind == Kind::Sobel)
                {
                    const int gx = (l[2] + 2 * l[5] + l[8]) - (l[0] + 2 * l[3] + l[6]);
                    const int gy = (l[6] + 2 * l[7] + l[8]) - (l[0] + 2 * l[1] + l[2]);
                    value = static_cast<int>(std::lround(std::sqrt(static_cast<double>(gx * gx + gy * gy))));
                }
                else
                {
                    value = std::abs(4 * l[4] - (l[1] + l[3] + l[5] + l[7]));
                }
                const uint32_t v = Clamp255(value);
                out[x] = (center & 0xFF000000u) | (v << 16) | (v << 8) | v;
            });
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
REGISTER_FILTER(130, L"필터 (3×3)", [] { return std::make_unique<ImageProc::EdgeFilter>(ImageProc::EdgeFilter::Kind::Sobel); })
REGISTER_FILTER(140, L"필터 (3×3)", [] { return std::make_unique<ImageProc::EdgeFilter>(ImageProc::EdgeFilter::Kind::Laplacian); })
REGISTER_FILTER(150, L"필터 (3×3)", [] { return std::make_unique<ImageProc::CustomKernelFilter>(); })
