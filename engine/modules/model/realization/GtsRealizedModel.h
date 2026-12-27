#pragma once
#include <string>
#include <variant>
#include "GtsRealizedGeometry.h"
#include "GtsModelHandle.h"

struct GtsRealizedModelOccurrence
{
    uint32_t                modelNodeIndex = 0;
    uint32_t                geometryIndex  = 0;
    std::optional<uint32_t> skinBindingIndex;
    std::optional<uint32_t> hierarchyUseIndex;
    std::optional<uint32_t> poseNodeIndex;
    std::optional<uint32_t> garmentIndex;
};

// Shared derived definition. Hierarchy, bindings, materials and dependencies stay in model.
struct GtsRealizedModel
{
    GtsModelHandle model;
    // Prepared before const publication; deterministic hierarchy errors remain extraction errors.
    std::variant<std::vector<glm::mat4>, std::string> authoredNodeTransforms;
    std::vector<GtsRealizedGeometry>                  geometry;
    std::vector<GtsRealizedModelOccurrence>           occurrences;
};
