#pragma once

// 픽셀 하나씩 독립적으로 바꾸는 필터 (이웃을 보지 않음).
// 모두 256칸 LUT(Look-Up Table)를 Prepare에서 한 번 만들고, 픽셀마다 표를 한 번 찾아 처리한다.

#include "ImageProc/Filter.h"

#include <array>

namespace ImageProc
{
    class PointFilterBase : public FilterBase
    {
    public:
        void Prepare(const ImageView& src, const Rect& roi) override;
        void ApplyRows(const ImageView& src, const ImageView& dst, const Rect& roi,
                       int rowBegin, int rowEnd) const override;

    protected:
        enum class Mode
        {
            PerChannel, // R, G, B 각각 LUT
            Luma,       // 휘도를 구해 LUT → 결과는 회색 (R = G = B)
        };
        explicit PointFilterBase(Mode mode) : m_mode(mode) {}

        // m_lut를 채운다.
        virtual void BuildLut(const ImageView& src, const Rect& roi) = 0;

        std::array<uint8_t, 256> m_lut{};

    private:
        Mode m_mode;
    };

    // 그레이스케일: Y = (77R + 150G + 29B + 128) >> 8 (BT.601)
    class GrayscaleFilter : public PointFilterBase
    {
    public:
        GrayscaleFilter() : PointFilterBase(Mode::Luma) {}
        const char* Name() const override { return "grayscale"; }
        std::wstring DisplayName() const override { return L"그레이스케일"; }

    protected:
        void BuildLut(const ImageView& src, const Rect& roi) override;
    };

    // 밝기/대비: out = clamp(α·(in − 128) + 128 + β), α = 대비% / 100, β = 밝기
    class BrightnessContrastFilter : public PointFilterBase
    {
    public:
        BrightnessContrastFilter();
        const char* Name() const override { return "brightness"; }
        std::wstring DisplayName() const override { return L"밝기/대비"; }

    protected:
        void BuildLut(const ImageView& src, const Rect& roi) override;
    };

    // 이진화: 휘도 Y > T 이면 255(흰색), 아니면 0(검정). 반전하면 반대.
    // Otsu를 켜면 roi의 휘도 히스토그램에서 T를 자동으로 정한다.
    class ThresholdFilter : public PointFilterBase
    {
    public:
        enum Param : size_t
        {
            kThreshold,
            kOtsu,
            kInvert,
        };
        ThresholdFilter();
        const char* Name() const override { return "threshold"; }
        std::wstring DisplayName() const override { return L"이진화"; }
        int EffectiveValue(size_t index) const override;
        std::string AutoInfo() const override;

        int UsedThreshold() const { return m_used; }

    protected:
        void BuildLut(const ImageView& src, const Rect& roi) override;

    private:
        int m_used = 128; // 마지막 Prepare에서 쓴 임계값
    };
}
