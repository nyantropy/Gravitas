#pragma once

#include <string>

namespace gts::tools
{
    struct ToolGeneratedComponent
    {
    };

    struct ToolEntityLabelComponent
    {
        std::string name;
        std::string category;
        bool        selectable = true;
    };
} // namespace gts::tools
