#include "ImageProc/PointFilters.h"
#include "ImageProc/FilterRegistry.h"
#include "ImageProc/Histogram.h"

#include <cmath>

namespace ImageProc
{
    void PointFilterBase::Prepare(const ImageView& src, const Rect& roi)
    {
        BuildLut(src, roi);
    }

    void PointFilterBase::ApplyRows(const ImageView& src, const ImageView& dst, const Rect& roi,
                                    int rowBegin, int rowEnd) const
    {
        const uint8_t* lut = m_lut.data();
        for (int y = rowBegin; y < rowEnd; ++y)
        {
            const uint32_t* s = src.Row(y) + roi.x;
            uint32_t* d = dst.Row(y) + roi.x;
            if (m_mode == Mode::Luma)
            {
                for (int x = 0; x < roi.width; ++x)
                {
                    const uint32_t p = s[x];
                    if (IsFullyTransparent(p))
                    {
                        d[x] = p;
                        continue;
                    }
                    const uint32_t v = lut[Luma(p)];
                    d[x] = (p & 0xFF000000u) | (v << 16) | (v << 8) | v; // 투명도는 그대로
                }
            }
            else
            {
                for (int x = 0; x < roi.width; ++x)
                {
                    const uint32_t p = s[x];
                    if (IsFullyTransparent(p))
                    {
                        d[x] = p;
                        continue;
                    }
                    d[x] = (p & 0xFF000000u) | (static_cast<uint32_t>(lut[(p >> 16) & 0xFF]) << 16)
                        | (static_cast<uint32_t>(lut[(p >> 8) & 0xFF]) << 8) | lut[p & 0xFF];
                }
            }
        }
    }

    // ---------------------------------------------------------------------------

    void GrayscaleFilter::BuildLut(const ImageView& /*src*/, const Rect& /*roi*/)
    {
        for (int i = 0; i < 256; ++i)
            m_lut[i] = static_cast<uint8_t>(i);
    }

    // ---------------------------------------------------------------------------

    BrightnessContrastFilter::BrightnessContrastFilter() : PointFilterBase(Mode::PerChannel)
    {
        AddParam(ParamSpec{ "b", L"밝기", -255, 255, 0 });
        AddParam(ParamSpec{ "c", L"대비 (%)", 0, 400, 100 });
    }

    void BrightnessContrastFilter::BuildLut(const ImageView& /*src*/, const Rect& /*roi*/)
    {
        const int beta = Value(0);
        const int contrast = Value(1); // α × 100
        for (int i = 0; i < 256; ++i)
        {
            // 정수로 계산하고 반올림: (c·(i − 128) + 100·(128 + β)) / 100
            const int numerator = contrast * (i - 128) + 100 * (128 + beta);
            const int value = numerator >= 0 ? (numerator + 50) / 100 : -((-numerator + 50) / 100);
            m_lut[i] = static_cast<uint8_t>((std::max)(0, (std::min)(255, value)));
        }
    }

    // ---------------------------------------------------------------------------

    ThresholdFilter::ThresholdFilter() : PointFilterBase(Mode::Luma)
    {
        AddParam(ParamSpec{ "t", L"임계값 (T)", 0, 255, 128, false, static_cast<int>(kOtsu) });
        AddParam(ParamSpec{ "otsu", L"Otsu 자동 임계값", 0, 1, 0, true });
        AddParam(ParamSpec{ "invert", L"결과 반전 (어두운 쪽을 흰색으로)", 0, 1, 0, true });
    }

    int ThresholdFilter::EffectiveValue(size_t index) const
    {
        return index == kThreshold ? m_used : Value(index);
    }

    std::string ThresholdFilter::AutoInfo() const
    {
        return "T=" + std::to_string(m_used) + (Value(kOtsu) != 0 ? " (Otsu)" : "");
    }

    void ThresholdFilter::BuildLut(const ImageView& src, const Rect& roi)
    {
        m_used = Value(kOtsu) != 0 ? OtsuThreshold(ComputeHistogram(src, roi).gray) : Value(kThreshold);
        const bool invert = Value(kInvert) != 0;
        for (int i = 0; i < 256; ++i)
            m_lut[i] = ((i > m_used) != invert) ? 255 : 0;
    }
}

// 메뉴 순서와 위치 (L""은 [비전] 메뉴 최상위)
REGISTER_FILTER(10, L"", [] { return std::make_unique<ImageProc::GrayscaleFilter>(); })
REGISTER_FILTER(20, L"", [] { return std::make_unique<ImageProc::BrightnessContrastFilter>(); })
REGISTER_FILTER(30, L"", [] { return std::make_unique<ImageProc::ThresholdFilter>(); })
