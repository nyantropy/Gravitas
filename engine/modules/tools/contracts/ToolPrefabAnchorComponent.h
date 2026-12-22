#pragma once

#include <string>

namespace gts::tools
{
    // The scene owns this transform. World can replace its named prefab child on reload.
    struct ToolPrefabAnchorComponent
    {
        std::string name;
    };
} // namespace gts::tools
