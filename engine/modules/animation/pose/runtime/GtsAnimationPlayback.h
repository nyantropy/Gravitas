#pragma once

#include <cstdint>
#include <optional>
#include "GtsAnimationPose.h"

struct GtsAnimationClipAsset;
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
