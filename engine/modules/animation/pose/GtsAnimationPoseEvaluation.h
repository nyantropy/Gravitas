#pragma once

#include <optional>
#include <string>
#include <vector>

#include "GtsAnimationPose.h"

struct GtsAnimationHierarchy;
struct GtsAnimationClipAsset;

struct GtsAnimationPoseEvaluationError
{
    std::string code;
    std::string message;
    std::string location;
};

class GtsAnimationPoseEvaluationResult
{
    public:
    bool                                                succeeded() const;
    const GtsAnimationPose*                             pose() const;
    const std::vector<GtsAnimationPoseEvaluationError>& diagnostics() const;

    private:
    friend class GtsAnimationClipBinding;
    static GtsAnimationPoseEvaluationResult sample(const GtsAnimationHierarchy& hierarchy,
                                                   const GtsAnimationClipAsset& clip,
                                                   float                        timeSeconds,
                                                   const GtsAnimationPose*      source = nullptr,
                                                   float                        weight = 1);
    friend GtsAnimationPoseEvaluationResult evaluateGtsDefaultPose(const GtsAnimationHierarchy&);
    friend GtsAnimationPoseEvaluationResult
    evaluateGtsAnimationPose(const GtsAnimationHierarchy&, const GtsAnimationClipAsset&, float);
    GtsAnimationPoseEvaluationResult(std::optional<GtsAnimationPose>              pose,
                                     std::vector<GtsAnimationPoseEvaluationError> diagnostics);

    std::optional<GtsAnimationPose>              evaluatedPose;
    std::vector<GtsAnimationPoseEvaluationError> errors;
};

[[nodiscard]] GtsAnimationPoseEvaluationResult evaluateGtsDefaultPose(const GtsAnimationHierarchy& hierarchy);

// finite time within inclusive [0, duration]; no looping, wrapping or clip-time clamping
[[nodiscard]] GtsAnimationPoseEvaluationResult
evaluateGtsAnimationPose(const GtsAnimationHierarchy& hierarchy, const GtsAnimationClipAsset& clip, float timeSeconds);
