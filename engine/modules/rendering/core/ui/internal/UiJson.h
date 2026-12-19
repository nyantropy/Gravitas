#pragma once

#include <string>
#include <vector>

class GtsJsonValue;

namespace gts::ui::detail
{
    std::vector<std::string> readStringArray(const GtsJsonValue* value);
}
