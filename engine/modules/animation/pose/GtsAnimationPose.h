#pragma once

#include <vector>

#include "GtsHierarchyCompatibility.h"

// evaluated occurrence data, indexed exactly like the supplied skeleton's nodes
// Rigid props share this indexing contract. Their reference space is model space.
struct GtsAnimationPose
{
    // Exact indexing contract, independent of skeleton object lifetime or display names.
    GtsHierarchyCompatibility          hierarchyCompatibility;
    std::vector<GtsNodeLocalTransform> localTransforms;
    // node-local coordinates -> skeleton reference space; no world placement or inverse binds
    std::vector<glm::mat4> modelTransforms;
    // Indexed by pose node. Empty for hierarchies without morph targets.
    std::vector<std::vector<float>> morphWeights;
};
