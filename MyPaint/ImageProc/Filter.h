#pragma once

// 비전 필터의 공통 인터페이스.
//
// 필터 하나 = FilterBase를 상속한 클래스 하나 + FilterRegistry 등록 한 줄.
// 메뉴, 파라미터 대화 상자, 레시피(M4-b), 로그는 이 인터페이스만 보고 동작하므로
// 새 필터를 추가해도 그쪽 코드는 바뀌지 않는다. (OCP)
//
// 처리 순서: Prepare(이미지 전체를 봐야 하는 계산: Otsu 임계값, LUT 등) → ApplyRows(행 범위, 서로 독립)
// ApplyRows를 행 범위로 나눈 것은 멀티스레드(M5)에서 행 묶음을 나눠 실행하기 위해서다.

#include "ImageProc/ImageView.h"

#include <string>
#include <vector>

namespace ImageProc
{
    // 정수 파라미터 하나의 설명. UI(슬라이더/체크 상자)와 레시피 문자열이 이것으로 만들어진다.
    struct ParamSpec
    {
        std::string key;        // 레시피 키 (영문 소문자). 예: "t", "otsu"
        std::wstring label;     // UI에 보이는 이름
        int minValue = 0;
        int maxValue = 0;
        int defaultValue = 0;
        bool isFlag = false;    // 0/1 체크 상자. 레시피에서는 이름만 쓴다 (threshold:otsu)
        int autoWhenFlag = -1;  // 이 번호의 플래그가 켜지면 값을 필터가 정한다 (UI에서 비활성, 결과 값 표시)
    };

    class FilterBase
    {
    public:
        virtual ~FilterBase() = default;

        // 레시피와 등록부에서 쓰는 이름 (영문 소문자, 고유). 예: "gaussian"
        virtual const char* Name() const = 0;
        // 화면(메뉴, 상태 표시줄)에 보이는 이름. 예: "가우시안 블러 (3×3)"
        virtual std::wstring DisplayName() const = 0;

        const std::vector<ParamSpec>& Params() const { return m_specs; }
        int Value(size_t index) const { return m_values[index]; }
        // 범위를 벗어나면 잘라서 넣는다.
        void SetValue(size_t index, int value);
        int ValueOf(const std::string& key) const;

        // 레시피 인자 목록으로 파라미터를 정한다. 형식: "key=값", 순서대로의 "값", 플래그 이름 "otsu".
        // 실패하면 false와 오류 설명. (실패해도 앞에서 읽은 값은 바뀌어 있을 수 있다)
        bool SetParams(const std::vector<std::string>& args, std::string& error);
        // 기본값과 다른 파라미터만 "key=값" 또는 플래그 이름으로, ':'로 이어 붙인다. 예: "t=100:invert"
        std::string ParamsToString() const;

        // Prepare 뒤 실제로 쓰인 값 (예: Otsu가 정한 임계값). 자동이 아니면 Value와 같다.
        virtual int EffectiveValue(size_t index) const { return Value(index); }
        // 자동으로 정해진 값 설명 (상태 표시줄, 로그). 예: "T=117"
        virtual std::string AutoInfo() const { return std::string(); }

        // 결과 픽셀 하나를 만들 때 읽는 이웃 범위 (3×3이면 1). 행 분할과 ROI 주변 복사에 쓴다.
        virtual int Margin() const { return 0; }

        // 이미지 전체를 보는 계산 (Otsu 등). ThreadCount()만큼 나눠 계산해도 된다.
        virtual void Prepare(const ImageView& src, const Rect& roi);
        // src를 읽어 dst의 roi 안 [rowBegin, rowEnd) 행을 모두 쓴다. src와 dst는 같은 크기의 다른 메모리.
        // roi 밖의 dst는 건드리지 않는다. 완전히 투명한 픽셀은 색을 바꾸지 않는다(이웃을 섞는 필터 제외).
        virtual void ApplyRows(const ImageView& src, const ImageView& dst, const Rect& roi,
                               int rowBegin, int rowEnd) const = 0;

        // ApplyFilter가 정한다. Prepare에서 히스토그램 등을 병렬로 셀 때 쓴다.
        void SetThreadCount(int threads) { m_threads = threads < 1 ? 1 : threads; }
        int ThreadCount() const { return m_threads; }

    protected:
        // 파생 클래스의 생성자에서 부른다. 등록 순서가 파라미터 번호다.
        size_t AddParam(const ParamSpec& spec);

    private:
        std::vector<ParamSpec> m_specs;
        std::vector<int> m_values;
        int m_threads = 1;
    };

    // roi를 이미지 안으로 자른다.
    Rect ClipRect(const Rect& roi, int width, int height);
    // view의 rect 부분을 가리키는 view (복사하지 않음). rect는 view 안이어야 한다.
    ImageView SubView(const ImageView& view, const Rect& rect);

    // 필터를 한 번 적용한다: Prepare + roi의 모든 행.
    // threads > 1이면 roi의 행을 묶음으로 나눠 병렬 처리한다 (작은 roi는 단일). 결과는 스레드 수와 관계없이 같다.
    void ApplyFilter(FilterBase& filter, const ImageView& src, const ImageView& dst, const Rect& roi, int threads = 1);

    // BT.601 휘도. 고정소수점 (77R + 150G + 29B + 128) >> 8. 가중치 합이 256이라 흰색은 255가 된다.
    inline uint8_t Luma(uint32_t pixel)
    {
        const uint32_t r = (pixel >> 16) & 0xFF;
        const uint32_t g = (pixel >> 8) & 0xFF;
        const uint32_t b = pixel & 0xFF;
        return static_cast<uint8_t>((77 * r + 150 * g + 29 * b + 128) >> 8);
    }

    inline bool IsFullyTransparent(uint32_t pixel)
    {
        return (pixel >> 24) == 255;
    }
}
