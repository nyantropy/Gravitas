#include "UiJson.h"

#include "GtsJsonValue.h"

namespace gts::ui::detail
{
    std::vector<std::string> readStringArray(const GtsJsonValue* value)
    {
        std::vector<std::string> result;
        const auto*              array = value == nullptr ? nullptr : value->tryArray();
        if (array == nullptr)
            return result;
        for (const GtsJsonValue& item : *array)
        {
            if (const auto text = item.tryString())
                result.push_back(*text);
        }
        return result;
    }
} // namespace gts::ui::detail
