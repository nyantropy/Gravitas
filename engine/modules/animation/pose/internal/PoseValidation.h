#pragma once

struct GtsAnimationHierarchy;
struct GtsAnimationPose;
struct GtsAnimationPoseValidationResult;

namespace gts::animation::detail
{
    // The caller checks the hierarchy contract. These values can change between samples.
    void validatePoseValues(const GtsAnimationPose&           pose,
                            const GtsAnimationHierarchy&      hierarchy,
                            GtsAnimationPoseValidationResult& result);
} // namespace gts::animation::detail
