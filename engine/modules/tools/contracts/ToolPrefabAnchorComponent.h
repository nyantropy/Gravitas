#pragma once

#include <string>
#include <vector>
#include "Entity.h"

namespace gts::tools
{
    // The scene owns this transform. World can replace its named prefab child on reload.
    struct ToolPrefabAnchorComponent
    {
        std::string name;
        // The host depends on these top-level branches retaining their names and hierarchy.
        std::vector<std::string> requiredBranches{};
    };

    // A runtime representation can stand in for a named child of a scene placement.
    // Resolve through the anchor because opening the document replaces its entities.
    struct ToolSelectionProxyComponent
    {
        Entity      anchor;
        std::string attachment;
        bool        enabled = true;
    };
} // namespace gts::tools
