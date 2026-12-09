#pragma once

// 3×3 컨볼루션. 커널은 데이터(계수 9개, 나눗수, 오프셋)라서 프리셋 추가는 등록 한 줄이면 된다.
//
//   out = clamp(Σ k[i]·in[i] / divisor + offset, 0, 255)   (채널별, 정수로 누적한 뒤 마지막에 반올림·clamp)
//
// - 경계: 복제(replicate). 이미지 밖 이웃은 가장 가까운 가장자리 픽셀로 본다.
//   ROI에 적용할 때 ROI 바깥 이웃은 실제 이미지 픽셀을 읽는다.
// - 입력(src)과 출력(dst)은 다른 버퍼다. 제자리 계산은 이미 바뀐 이웃을 읽게 되므로 하지 않는다.
// - 투명한 픽셀이 섞여 있을 때 (투명한 곳의 색 값이 번져 가장자리가 검어지지 않도록):
//   · 계수 합 = 나눗수인 커널(흐리게, 선명하게): 투명도를 가중치로 색을 섞고(premultiplied), 투명도도 함께 섞는다.
//   · 그 밖의 커널(에지 검출 등): 투명한 이웃은 가운데 픽셀로 대신하고, 투명도는 가운데 픽셀 것을 유지한다.
//   모두 불투명하면(보통의 사진) 이 계산을 건너뛰는 빠른 경로를 쓴다.

#include "ImageProc/Filter.h"

namespace ImageProc
{
    struct Kernel3x3
    {
        int k[9];      // 행 우선: 왼쪽 위, 위, 오른쪽 위, 왼쪽, 가운데, ...
        int divisor;   // 0보다 커야 한다
        int offset;
    };

    class Convolution3x3Filter : public FilterBase
    {
    public:
        Convolution3x3Filter(const char* name, const wchar_t* displayName, const Kernel3x3& kernel);

        const char* Name() const override { return m_name; }
        std::wstring DisplayName() const override { return m_displayName; }
        int Margin() const override { return 1; }
        const Kernel3x3& Kernel() const { return m_kernel; }

        void Prepare(const ImageView& src, const Rect& roi) override;
        void ApplyRows(const ImageView& src, const ImageView& dst, const Rect& roi,
                       int rowBegin, int rowEnd) const override;

    protected:
        void SetKernel(const Kernel3x3& kernel);

    private:
        // 모두 불투명할 때의 빠른 경로: 행마다 채널을 한 번만 풀어 float 배열(B, G, R)로 만들고
        // 위·가운데·아래 세 행을 돌려 쓴다. 곱셈-덧셈 루프는 분기 없는 배열 연산이라 컴파일러가 벡터화한다.
        // (정수 값의 합이라 float로도 정확하다: |Σ k·v| ≤ 9 · 1024 · 255 < 2^24)
        void ApplyRowsOpaque(const ImageView& src, const ImageView& dst, const Rect& roi, int rowBegin, int rowEnd) const;

    private:
        const char* m_name;
        const wchar_t* m_displayName;
        Kernel3x3 m_kernel;
        bool m_normalized;     // 계수 합 = 나눗수
        bool m_opaque = false; // Prepare: roi와 그 이웃이 모두 불투명한지
    };

    // 사용자 정의 커널: 계수 9개(k1~k9, 행 우선), 나눗수(0이면 계수 합, 합이 0 이하면 1), 오프셋을 파라미터로 받는다.
    // 레시피 예: custom:0:-1:0:-1:5:-1:0:-1:0   (나눗수·오프셋 생략 = 자동, 0)
    class CustomKernelFilter : public Convolution3x3Filter
    {
    public:
        CustomKernelFilter();
        void Prepare(const ImageView& src, const Rect& roi) override;
        std::string AutoInfo() const override;
        // 파라미터로 만든 커널 (나눗수 자동 계산 반영)
        Kernel3x3 BuildKernel() const;
    };

    // 에지 검출. 휘도(Luma)로 계산하고 결과는 회색이다. 투명한 이웃은 가운데 픽셀로 대신한다.
    //   Sobel     : √(Gx² + Gy²), Gx = [-1 0 1; -2 0 2; -1 0 1], Gy = Gx의 전치
    //   Laplacian : |4·가운데 − 상하좌우 합|
    class EdgeFilter : public FilterBase
    {
    public:
        enum class Kind
        {
            Sobel,
            Laplacian,
        };
        explicit EdgeFilter(Kind kind) : m_kind(kind) {}
        const char* Name() const override;
        std::wstring DisplayName() const override;
        int Margin() const override { return 1; }
        void ApplyRows(const ImageView& src, const ImageView& dst, const Rect& roi,
                       int rowBegin, int rowEnd) const override;

    private:
        Kind m_kind;
    };

    // 기본 제공 커널
    namespace Kernels
    {
        constexpr Kernel3x3 kIdentity{ { 0, 0, 0, 0, 1, 0, 0, 0, 0 }, 1, 0 };
        constexpr Kernel3x3 kBoxBlur{ { 1, 1, 1, 1, 1, 1, 1, 1, 1 }, 9, 0 };
        constexpr Kernel3x3 kGaussian{ { 1, 2, 1, 2, 4, 2, 1, 2, 1 }, 16, 0 };
        constexpr Kernel3x3 kSharpen{ { 0, -1, 0, -1, 5, -1, 0, -1, 0 }, 1, 0 };
    }
}
