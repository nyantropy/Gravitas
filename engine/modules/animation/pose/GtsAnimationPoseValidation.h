#pragma once

#include <string>
#include <vector>

struct GtsAnimationPose;
struct GtsAnimationHierarchy;

struct GtsAnimationPoseValidationError
{
    std::string code;
    std::string message;
    std::string location;
};

struct GtsAnimationPoseValidationResult
{
    std::vector<GtsAnimationPoseValidationError> diagnostics;
    bool                                         isValid() const;
};

// validates the exact index contract, array sizes and transform values without rebuilding the hierarchy
[[nodiscard]] GtsAnimationPoseValidationResult validateGtsAnimationPose(const GtsAnimationPose&      pose,
                                                                        const GtsAnimationHierarchy& hierarchy);
