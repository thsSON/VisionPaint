#include "ImageProc/Pipeline.h"
#include "ImageProc/FilterRegistry.h"

#include <cctype>
#include <chrono>

namespace ImageProc
{
    namespace
    {
        // 공백을 모두 지우고 소문자로 (문법상 공백은 의미가 없다)
        std::string Normalize(const std::string& text)
        {
            std::string out;
            for (char c : text)
            {
                const unsigned char u = static_cast<unsigned char>(c);
                if (std::isspace(u))
                    continue;
                out += u < 0x80 ? static_cast<char>(std::tolower(u)) : c;
            }
            return out;
        }

        std::vector<std::string> Split(const std::string& text, char separator)
        {
            std::vector<std::string> parts;
            size_t start = 0;
            while (true)
            {
                const size_t pos = text.find(separator, start);
                parts.push_back(text.substr(start, pos == std::string::npos ? std::string::npos : pos - start));
                if (pos == std::string::npos)
                    break;
                start = pos + 1;
            }
            return parts;
        }
    }

    std::string StepToRecipe(const FilterBase& filter)
    {
        const std::string params = filter.ParamsToString();
        return params.empty() ? std::string(filter.Name()) : std::string(filter.Name()) + ":" + params;
    }

    bool Pipeline::Parse(const std::string& recipe, std::string& error)
    {
        std::vector<std::unique_ptr<FilterBase>> steps;
        const std::string text = Normalize(recipe);
        if (!text.empty())
        {
            const std::vector<std::string> items = Split(text, ',');
            for (size_t i = 0; i < items.size(); ++i)
            {
                const std::string prefix = std::to_string(i + 1) + "번째 단계";
                if (items[i].empty())
                {
                    error = prefix + "가 비어 있습니다 (쉼표가 연속되거나 끝에 있음)";
                    return false;
                }
                std::vector<std::string> tokens = Split(items[i], ':');
                const std::string name = tokens[0];
                std::unique_ptr<FilterBase> filter = FilterRegistry::Instance().Create(name);
                if (!filter)
                {
                    error = prefix + " '" + name + "': 알 수 없는 필터입니다";
                    return false;
                }
                tokens.erase(tokens.begin());
                std::string paramError;
                if (!filter->SetParams(tokens, paramError))
                {
                    error = prefix + " '" + items[i] + "': " + paramError;
                    return false;
                }
                steps.push_back(std::move(filter));
            }
        }
        m_steps = std::move(steps);
        return true;
    }

    std::string Pipeline::ToRecipe() const
    {
        std::string text;
        for (const auto& step : m_steps)
        {
            if (!text.empty())
                text += ", ";
            text += StepToRecipe(*step);
        }
        return text;
    }

    std::string Pipeline::Describe(const std::vector<StepResult>& results) const
    {
        std::string text;
        for (size_t i = 0; i < m_steps.size(); ++i)
        {
            if (!text.empty())
                text += ",";
            text += StepToRecipe(*m_steps[i]);
            if (i < results.size() && !results[i].autoInfo.empty())
                text += "(" + results[i].autoInfo + ")";
        }
        return text;
    }

    int Pipeline::Margin() const
    {
        int margin = 0;
        for (const auto& step : m_steps)
            margin = (std::max)(margin, step->Margin());
        return margin;
    }

    std::vector<Pipeline::StepResult> Pipeline::Run(const ImageView& src, const ImageView& dst, const Rect& roi, int threads)
    {
        std::vector<StepResult> results;
        if (m_steps.empty())
        {
            // 단계가 없으면 roi를 원본 그대로 복사
            const Rect r = ClipRect(roi, src.width, src.height);
            for (int y = r.y; y < r.y + r.height; ++y)
                std::copy(src.Row(y) + r.x, src.Row(y) + r.x + r.width, dst.Row(y) + r.x);
            return results;
        }

        // 중간 결과 버퍼. roi 바깥이 원본이어야 다음 단계가 roi 경계의 이웃을 원본으로 읽는다.
        Image buffers[2];
        const size_t count = m_steps.size();
        if (count >= 2)
            buffers[0] = Image::CopyOf(src);
        if (count >= 3)
            buffers[1] = buffers[0];

        ImageView current = src;
        for (size_t i = 0; i < count; ++i)
        {
            const ImageView out = (i + 1 == count) ? dst : buffers[i % 2].View();
            const auto start = std::chrono::steady_clock::now();
            ApplyFilter(*m_steps[i], current, out, roi, threads);
            StepResult result;
            result.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            result.autoInfo = m_steps[i]->AutoInfo();
            results.push_back(result);
            current = out;
        }
        return results;
    }
}
