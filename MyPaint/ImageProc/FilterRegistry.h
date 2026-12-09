#pragma once

// 필터 등록부: 이름 → 생성 함수.
//
// 필터 파일(.cpp) 끝에 등록 한 줄을 두면 프로그램이 시작할 때 자동으로 등록되고,
// [비전] 메뉴, 파라미터 대화 상자, 레시피 파서가 이 목록에서 필터를 만든다.
//
//   REGISTER_FILTER(30, L"", [] { return std::make_unique<ThresholdFilter>(); });

#include "ImageProc/Filter.h"

#include <functional>
#include <memory>

namespace ImageProc
{
    using FilterFactory = std::function<std::unique_ptr<FilterBase>()>;

    struct FilterInfo
    {
        std::string name;         // FilterBase::Name()
        std::wstring displayName; // FilterBase::DisplayName()
        std::wstring category;    // 메뉴 하위 묶음 이름. 비어 있으면 최상위
        int order = 0;            // 메뉴 순서 (작을수록 위)
        bool hasParams = false;   // 파라미터 대화 상자가 필요한지
        int margin = 0;           // FilterBase::Margin()
        FilterFactory create;
    };

    class FilterRegistry
    {
    public:
        static FilterRegistry& Instance();

        // 이름이 겹치면 등록하지 않고 false.
        bool Register(int order, const std::wstring& category, FilterFactory factory);
        // 없는 이름이면 nullptr.
        std::unique_ptr<FilterBase> Create(const std::string& name) const;
        const FilterInfo* Find(const std::string& name) const;
        // order 순서
        const std::vector<FilterInfo>& Filters() const { return m_filters; }
        // 등록된 필터 중 가장 큰 이웃 범위 (파이프라인은 단계가 바뀔 수 있어 이것으로 원본 주변을 확보한다)
        int MaxMargin() const;

    private:
        FilterRegistry() = default;
        std::vector<FilterInfo> m_filters;
    };
}

#define IMAGEPROC_CONCAT_INNER(a, b) a##b
#define IMAGEPROC_CONCAT(a, b) IMAGEPROC_CONCAT_INNER(a, b)
// 정적 초기화로 등록한다. (함수 안의 static 등록부를 쓰므로 초기화 순서 문제가 없다)
#define REGISTER_FILTER(order, category, factory)                                                     \
    namespace                                                                                         \
    {                                                                                                 \
        const bool IMAGEPROC_CONCAT(g_filterRegistered, __LINE__) =                                   \
            ::ImageProc::FilterRegistry::Instance().Register((order), (category), (factory));         \
    }
