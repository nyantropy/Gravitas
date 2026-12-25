#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "GtsNodeTransform.h"
#include "GtsHierarchyValidation.h"

struct GtsAnimationHierarchy;

struct GtsHierarchyCompatibilityNode
{
    GtsAnimationNodeId      id;
    std::optional<uint32_t> parentIndex;
    GtsNodeLocalTransform   defaultLocalTransform;
    std::vector<float>      defaultMorphWeights;
};

// self-contained structural requirement - records have no asset identity, names,
// or references back to the source skeleton; published contents are read-only
class GtsHierarchyCompatibility
{
    public:
    GtsHierarchyCompatibility() = default;
    // explicit record construction requires validation, just like asset input
    // producers deriving from an asset should use makeGtsSkeletonCompatibility
    // The operation is now named makeGtsHierarchyCompatibility for all animated models.
    explicit GtsHierarchyCompatibility(std::vector<GtsHierarchyCompatibilityNode> nodes);

    const std::vector<GtsHierarchyCompatibilityNode>& nodes() const;

    private:
    // Sampled poses retain the clip's immutable contract without copying every node and weight per frame.
    std::shared_ptr<const std::vector<GtsHierarchyCompatibilityNode>> nodeContracts;
};

class GtsHierarchyCompatibilityResult
{
    public:
    bool                                            succeeded() const;
    const GtsHierarchyCompatibility*                compatibility() const;
    const std::vector<GtsHierarchyValidationError>& diagnostics() const;

    private:
    friend GtsHierarchyCompatibilityResult makeGtsHierarchyCompatibility(const GtsAnimationHierarchy& hierarchy);
    GtsHierarchyCompatibilityResult() = default;
    std::optional<GtsHierarchyCompatibility> value;
    GtsHierarchyValidationResult             validation;
};

// invalid input returns diagnostics and no descriptor, while the result owns a snapshot
[[nodiscard]] GtsHierarchyCompatibilityResult makeGtsHierarchyCompatibility(const GtsAnimationHierarchy& hierarchy);

// invalid descriptors never match, including themselves - exact numeric equality
// retains transform alternatives and quaternion signs
[[nodiscard]] bool areGtsHierarchyCompatibilitiesEqual(const GtsHierarchyCompatibility& left,
                                                       const GtsHierarchyCompatibility& right);
[[nodiscard]] bool isGtsHierarchyCompatible(const GtsAnimationHierarchy&     hierarchy,
                                            const GtsHierarchyCompatibility& expected);
