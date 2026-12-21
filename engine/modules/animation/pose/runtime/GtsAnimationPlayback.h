#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include "GtsAnimationPose.h"

struct GtsAnimationClipAsset;
struct GtsAnimationClipValidationResult;
struct GtsAnimationHierarchy;

struct GtsPlaybackOptions
{
    float speed   = 1;
    bool  looping = true;
    bool  reverse = false;
    bool  restart = false;
};

// Mutable occurrence state; clip indices belong to the caller's immutable clip collection.
struct GtsAnimationPlayback
{
    std::optional<uint32_t>         activeClip;
    double                          timeSeconds = 0;
    float                           speed       = 1;
    bool                            looping     = true;
    bool                            reverse     = false;
    bool                            completed   = false;
    std::optional<GtsAnimationPose> pose;
};

// Explicit delta, no wall clock; publishes time/pose together only after successful evaluation.
void advanceGtsAnimationPlayback(GtsAnimationPlayback&        playback,
                                 const GtsAnimationHierarchy& hierarchy,
                                 const GtsAnimationClipAsset& clip,
                                 double                       deltaSeconds);

// Both definitions must remain alive and unchanged for the lifetime of the binding.
class GtsAnimationClipBinding
{
    public:
    [[nodiscard]] static std::optional<GtsAnimationClipBinding>
         bind(std::reference_wrapper<const GtsAnimationHierarchy> hierarchy,
              std::reference_wrapper<const GtsAnimationClipAsset> clip,
              GtsAnimationClipValidationResult&                   validation);
    void advance(GtsAnimationPlayback& playback, double deltaSeconds) const;

    private:
    GtsAnimationClipBinding(const GtsAnimationHierarchy& hierarchy, const GtsAnimationClipAsset& clip);
    std::reference_wrapper<const GtsAnimationHierarchy> hierarchy;
    std::reference_wrapper<const GtsAnimationClipAsset> clip;
};
