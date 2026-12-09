#include "ImageProc/Filter.h"
#include "ImageProc/Parallel.h"

#include <cstdlib>

namespace ImageProc
{
    namespace
    {
        // 앞뒤 공백 없는 정수 문자열이면 true
        bool ParseInt(const std::string& text, int& value)
        {
            if (text.empty())
                return false;
            char* end = nullptr;
            const long parsed = std::strtol(text.c_str(), &end, 10);
            if (end == nullptr || *end != '\0' || parsed < -1000000 || parsed > 1000000)
                return false;
            value = static_cast<int>(parsed);
            return true;
        }
    }

    void FilterBase::SetValue(size_t index, int value)
    {
        const ParamSpec& spec = m_specs[index];
        m_values[index] = (std::max)(spec.minValue, (std::min)(spec.maxValue, value));
    }

    int FilterBase::ValueOf(const std::string& key) const
    {
        for (size_t i = 0; i < m_specs.size(); ++i)
        {
            if (m_specs[i].key == key)
                return m_values[i];
        }
        return 0;
    }

    size_t FilterBase::AddParam(const ParamSpec& spec)
    {
        m_specs.push_back(spec);
        m_values.push_back(spec.defaultValue);
        return m_specs.size() - 1;
    }

    bool FilterBase::SetParams(const std::vector<std::string>& args, std::string& error)
    {
        size_t positional = 0; // 다음 순서 인자가 들어갈 (플래그가 아닌) 파라미터
        for (const std::string& arg : args)
        {
            const size_t eq = arg.find('=');
            const std::string key = eq == std::string::npos ? arg : arg.substr(0, eq);

            // 1) 이름이 있는 인자: key=값 또는 플래그 이름
            size_t index = m_specs.size();
            for (size_t i = 0; i < m_specs.size(); ++i)
            {
                if (m_specs[i].key == key)
                    index = i;
            }
            if (index < m_specs.size())
            {
                const ParamSpec& spec = m_specs[index];
                int value = 1;
                if (eq != std::string::npos && !ParseInt(arg.substr(eq + 1), value))
                {
                    error = std::string(Name()) + ": '" + arg + "'의 값이 정수가 아닙니다";
                    return false;
                }
                if (eq == std::string::npos && !spec.isFlag)
                {
                    error = std::string(Name()) + ": '" + key + "'에 값이 없습니다 (" + key + "=값)";
                    return false;
                }
                if (value < spec.minValue || value > spec.maxValue)
                {
                    error = std::string(Name()) + ": " + key + " 값은 " + std::to_string(spec.minValue) + "~"
                        + std::to_string(spec.maxValue) + " 범위여야 합니다";
                    return false;
                }
                m_values[index] = value;
                continue;
            }

            // 2) 순서대로의 값
            int value = 0;
            if (eq != std::string::npos || !ParseInt(arg, value))
            {
                error = std::string(Name()) + ": 알 수 없는 인자 '" + arg + "'";
                return false;
            }
            while (positional < m_specs.size() && m_specs[positional].isFlag)
                ++positional;
            if (positional >= m_specs.size())
            {
                error = std::string(Name()) + ": 인자가 너무 많습니다 ('" + arg + "')";
                return false;
            }
            const ParamSpec& spec = m_specs[positional];
            if (value < spec.minValue || value > spec.maxValue)
            {
                error = std::string(Name()) + ": " + spec.key + " 값은 " + std::to_string(spec.minValue) + "~"
                    + std::to_string(spec.maxValue) + " 범위여야 합니다";
                return false;
            }
            m_values[positional++] = value;
        }
        return true;
    }

    std::string FilterBase::ParamsToString() const
    {
        std::string text;
        for (size_t i = 0; i < m_specs.size(); ++i)
        {
            const ParamSpec& spec = m_specs[i];
            if (m_values[i] == spec.defaultValue)
                continue;
            // 자동으로 정해지는 값은 플래그가 켜져 있으면 의미가 없으므로 쓰지 않는다.
            if (spec.autoWhenFlag >= 0 && m_values[static_cast<size_t>(spec.autoWhenFlag)] != 0)
                continue;
            if (!text.empty())
                text += ':';
            if (spec.isFlag)
            {
                if (m_values[i] != 0)
                    text += spec.key;
                else
                    text += spec.key + "=0";
            }
            else
            {
                text += spec.key + "=" + std::to_string(m_values[i]);
            }
        }
        return text;
    }

    void FilterBase::Prepare(const ImageView& /*src*/, const Rect& /*roi*/)
    {
    }

    Rect ClipRect(const Rect& roi, int width, int height)
    {
        const int left = (std::max)(0, roi.x);
        const int top = (std::max)(0, roi.y);
        const int right = (std::min)(width, roi.x + roi.width);
        const int bottom = (std::min)(height, roi.y + roi.height);
        if (right <= left || bottom <= top)
            return Rect{};
        return Rect{ left, top, right - left, bottom - top };
    }

    ImageView SubView(const ImageView& view, const Rect& rect)
    {
        return ImageView{ reinterpret_cast<uint8_t*>(view.Row(rect.y) + rect.x), rect.width, rect.height, view.stride };
    }

    void ApplyFilter(FilterBase& filter, const ImageView& src, const ImageView& dst, const Rect& roi, int threads)
    {
        const Rect r = ClipRect(roi, src.width, src.height);
        if (r.width <= 0 || r.height <= 0)
            return;
        const int n = EffectiveThreadCount(threads, static_cast<long long>(r.width) * r.height, r.height);
        filter.SetThreadCount(n);
        filter.Prepare(src, r);
        const FilterBase& f = filter;
        ParallelRows(r.y, r.y + r.height, n, [&](int, int rowBegin, int rowEnd) { f.ApplyRows(src, dst, r, rowBegin, rowEnd); });
    }
}
