#pragma once

#include <array>
#include "CompositionDocument.h"

namespace gts::tools
{
    struct PrefabSelection
    {
        explicit PrefabSelection(const CompositionDocument&, const assets::AssetCatalog&);
        scene::Composition           definition;
        NodePath                     parent;
        std::vector<NodePath>        paths;
        std::array<glm::vec3, 3>     pivots;
        std::optional<scene::Marker> marker;
    };

    std::vector<scene::Node>& branchAt(scene::Composition&, const NodePath&);
    TransformComponent        localPose(const glm::mat4& matrix);
} // namespace gts::tools
