#include "GtsAnimationPlayback.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include "GtsAnimationPoseEvaluation.h"
#include "GtsAnimationPoseValidation.h"
#include "GtsHierarchyCompatibility.h"
#include "internal/PoseValidation.h"
#include "GtsAnimationClipAsset.h"
#include "GtsAnimationClipValidation.h"

namespace
{
    void validatePlayback(const GtsAnimationPlayback& playback, double timeSeconds)
    {
        if (!playback.activeClip || !std::isfinite(playback.speed) || playback.speed < 0 ||
            !std::isfinite(timeSeconds) || timeSeconds < 0)
            throw std::invalid_argument("Invalid animation playback time, speed or unselected clip");
    }

    double playbackTime(const GtsAnimationPlayback& playback, const GtsAnimationClipAsset& clip, double deltaSeconds)
    {
        validatePlayback(playback, playback.timeSeconds);
        if (!std::isfinite(deltaSeconds) || deltaSeconds < 0 || !std::isfinite(clip.durationSeconds) ||
            clip.durationSeconds < 0)
            throw std::invalid_argument("Invalid animation playback delta or duration");
        double nextTimeSeconds =
            playback.timeSeconds + deltaSeconds * (playback.reverse ? -playback.speed : playback.speed);
        if (!std::isfinite(nextTimeSeconds))
            throw std::invalid_argument("Animation playback time overflow");
        if (clip.durationSeconds == 0)
            nextTimeSeconds = 0;
        else if (playback.looping)
        {
            // Keep the authored end pose when selecting a reverse clip.
            if (!playback.reverse || nextTimeSeconds != clip.durationSeconds)
                nextTimeSeconds = std::fmod(nextTimeSeconds, static_cast<double>(clip.durationSeconds));
            if (nextTimeSeconds < 0)
                nextTimeSeconds += clip.durationSeconds;
        }
        else
            nextTimeSeconds = std::clamp(nextTimeSeconds, 0.0, static_cast<double>(clip.durationSeconds));

        return nextTimeSeconds;
    }

    void publishPlayback(GtsAnimationPlayback&                   playback,
                         const GtsAnimationClipAsset&            clip,
                         double                                  nextTimeSeconds,
                         const GtsAnimationPoseEvaluationResult& result)
    {
        if (!result.succeeded())
            throw std::runtime_error("Animation playback evaluation failed: " + result.diagnostics().front().message);
        playback.pose        = *result.pose();
        playback.timeSeconds = nextTimeSeconds;
        playback.completed =
            !playback.looping && (playback.reverse ? nextTimeSeconds == 0 : nextTimeSeconds == clip.durationSeconds);
    }
} // namespace

void advanceGtsAnimationPlayback(GtsAnimationPlayback&        playback,
                                 const GtsAnimationHierarchy& hierarchy,
                                 const GtsAnimationClipAsset& clip,
                                 double                       deltaSeconds)
{
    const auto time = playbackTime(playback, clip, deltaSeconds);
    publishPlayback(playback, clip, time, evaluateGtsAnimationPose(hierarchy, clip, static_cast<float>(time)));
}

GtsAnimationClipBinding::GtsAnimationClipBinding(const GtsAnimationHierarchy& hierarchy,
                                                 const GtsAnimationClipAsset& clip)
    : hierarchy(hierarchy), clip(clip)
{
}

std::optional<GtsAnimationClipBinding>
GtsAnimationClipBinding::bind(std::reference_wrapper<const GtsAnimationHierarchy> hierarchy,
                              std::reference_wrapper<const GtsAnimationClipAsset> clip,
                              GtsAnimationClipValidationResult&                   validation)
{
    validation = validateGtsAnimationClip(clip, hierarchy);
    if (!validation.isValid())
        return std::nullopt;
    return GtsAnimationClipBinding(hierarchy, clip);
}

void GtsAnimationClipBinding::advance(GtsAnimationPlayback&   playback,
                                      double                  deltaSeconds,
                                      const GtsAnimationPose* source,
                                      float                   weight) const
{
    const auto time = playbackTime(playback, clip, deltaSeconds);
    if (!std::isfinite(weight) || weight < 0 || weight > 1)
        throw std::invalid_argument("Invalid animation blend weight or source pose");
    if (weight < 1)
    {
        // Binding already verified this immutable contract against the hierarchy.
        const auto& expected = clip.get().targetHierarchyCompatibility;
        if (!source || (&source->hierarchyCompatibility.nodes() != &expected.nodes() &&
                        !areGtsHierarchyCompatibilitiesEqual(source->hierarchyCompatibility, expected)))
            throw std::invalid_argument("Invalid animation blend weight or source pose");
        GtsAnimationPoseValidationResult validation;
        gts::animation::detail::validatePoseValues(*source, hierarchy, validation);
        if (!validation.isValid())
            throw std::invalid_argument("Invalid animation blend weight or source pose");
    }
    sample(playback, time, source, weight);
}

void GtsAnimationClipBinding::seek(GtsAnimationPlayback& playback, double timeSeconds) const
{
    validatePlayback(playback, timeSeconds);
    if (timeSeconds > clip.get().durationSeconds)
        throw std::invalid_argument("Animation seek time exceeds clip duration");
    sample(playback, timeSeconds, nullptr, 1);
}

void GtsAnimationClipBinding::sample(GtsAnimationPlayback&   playback,
                                     double                  timeSeconds,
                                     const GtsAnimationPose* source,
                                     float                   weight) const
{
    const auto result =
        GtsAnimationPoseEvaluationResult::sample(hierarchy, clip, static_cast<float>(timeSeconds), source, weight);
    publishPlayback(playback, clip, timeSeconds, result);
}
