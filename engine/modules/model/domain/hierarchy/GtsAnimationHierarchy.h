#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "GtsNodeTransform.h"

struct GtsAnimationNode
{
    GtsAnimationNodeId      id;
    std::string             name;
    std::optional<uint32_t> parentIndex;
    GtsNodeLocalTransform   defaultLocalTransform;
};

// reusable asset definition
struct GtsAnimationHierarchy
{
    std::string                   name;
    std::vector<GtsAnimationNode> nodes;
};

// both assets must be valid - compares ordered IDs, parents, and exact stored
// transform forms/components; asset and node display names are ignored
[[nodiscard]] bool areGtsHierarchiesCompatible(const GtsAnimationHierarchy& left, const GtsAnimationHierarchy& right);
