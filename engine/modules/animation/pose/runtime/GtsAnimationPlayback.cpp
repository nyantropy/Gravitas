#include "GtsAnimationPlayback.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include "GtsAnimationPoseEvaluation.h"
#include "GtsAnimationClipAsset.h"
#include "GtsAnimationClipValidation.h"

namespace
{
    double playbackTime(const GtsAnimationPlayback& playback, const GtsAnimationClipAsset& clip, double deltaSeconds)
    {
        if (!playback.activeClip || !std::isfinite(deltaSeconds) || deltaSeconds < 0 ||
            !std::isfinite(playback.speed) || playback.speed < 0 || !std::isfinite(playback.timeSeconds) ||
            playback.timeSeconds < 0 || !std::isfinite(clip.durationSeconds) || clip.durationSeconds < 0)
            throw std::invalid_argument("Invalid animation playback time, speed, duration or unselected clip");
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

void GtsAnimationClipBinding::advance(GtsAnimationPlayback& playback, double deltaSeconds) const
{
    const auto time = playbackTime(playback, clip, deltaSeconds);
    publishPlayback(
        playback, clip, time, GtsAnimationPoseEvaluationResult::sample(hierarchy, clip, static_cast<float>(time)));
}
