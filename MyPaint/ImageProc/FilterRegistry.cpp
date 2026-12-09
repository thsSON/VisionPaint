#include "ImageProc/FilterRegistry.h"

namespace ImageProc
{
    FilterRegistry& FilterRegistry::Instance()
    {
        static FilterRegistry registry;
        return registry;
    }

    bool FilterRegistry::Register(int order, const std::wstring& category, FilterFactory factory)
    {
        const std::unique_ptr<FilterBase> sample = factory();
        if (!sample || Find(sample->Name()) != nullptr)
            return false;

        FilterInfo info;
        info.name = sample->Name();
        info.displayName = sample->DisplayName();
        info.category = category;
        info.order = order;
        info.hasParams = !sample->Params().empty();
        info.margin = sample->Margin();
        info.create = std::move(factory);

        // order 순서를 유지하며 넣는다. (등록되는 순서는 파일 링크 순서에 따라 달라질 수 있다)
        auto it = m_filters.begin();
        while (it != m_filters.end() && it->order <= order)
            ++it;
        m_filters.insert(it, std::move(info));
        return true;
    }

    std::unique_ptr<FilterBase> FilterRegistry::Create(const std::string& name) const
    {
        const FilterInfo* info = Find(name);
        return info != nullptr ? info->create() : nullptr;
    }

    int FilterRegistry::MaxMargin() const
    {
        int margin = 0;
        for (const FilterInfo& info : m_filters)
            margin = (std::max)(margin, info.margin);
        return margin;
    }

    const FilterInfo* FilterRegistry::Find(const std::string& name) const
    {
        for (const FilterInfo& info : m_filters)
        {
            if (info.name == name)
                return &info;
        }
        return nullptr;
    }
}
