#pragma once

// 파이프라인: 여러 필터를 순서대로 적용한다. (비전 장비의 "검사 레시피")
//
// 레시피 문법: 필터이름[:파라미터[:파라미터...]] 을 쉼표로 잇는다. 공백은 무시하고 대소문자를 구분하지 않는다.
//   grayscale, gaussian, threshold:otsu
//   brightness:20:120, sharpen, threshold:128:invert
// 파라미터는 "key=값", 순서대로의 "값", 플래그 이름("otsu") 중 하나 (FilterBase::SetParams).

#include "ImageProc/Filter.h"

#include <memory>
#include <string>
#include <vector>

namespace ImageProc
{
    class Pipeline
    {
    public:
        struct StepResult
        {
            double ms = 0;
            std::string autoInfo; // 자동으로 정해진 값 (예: Otsu T)
        };

        std::vector<std::unique_ptr<FilterBase>>& Steps() { return m_steps; }
        const std::vector<std::unique_ptr<FilterBase>>& Steps() const { return m_steps; }
        bool Empty() const { return m_steps.empty(); }

        // 레시피를 해석해 단계를 바꾼다. 실패하면 단계는 그대로 두고 false와 오류 설명
        // ("2번째 단계 'blurr': 알 수 없는 필터입니다").
        bool Parse(const std::string& recipe, std::string& error);
        // "grayscale, gaussian, threshold:otsu"
        std::string ToRecipe() const;
        // 로그용: 자동 값을 괄호로 붙인다. "grayscale,threshold:otsu(T=117)"
        std::string Describe(const std::vector<StepResult>& results) const;

        // 단계들 중 가장 큰 이웃 범위
        int Margin() const;

        // src → dst. src와 dst는 같은 크기의 다른 메모리이고, dst의 roi만 쓴다.
        // 단계 사이에는 임시 버퍼 두 개를 번갈아 쓴다(ping-pong). roi 바깥은 모든 단계에서 원본이다.
        // 결과는 같은 필터를 하나씩 roi에 적용한 것과 같다. 메모리가 부족하면 std::bad_alloc.
        // threads: 단계마다 ApplyFilter에 넘기는 스레드 수
        std::vector<StepResult> Run(const ImageView& src, const ImageView& dst, const Rect& roi, int threads = 1);

    private:
        std::vector<std::unique_ptr<FilterBase>> m_steps;
    };

    // 필터 하나를 레시피 단계 문자열로: "threshold:otsu", "gaussian"
    std::string StepToRecipe(const FilterBase& filter);
}
