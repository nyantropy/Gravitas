#pragma once

#include <string>
#include <vector>

#include "GtsAnimationTrack.h"
#include "GtsHierarchyCompatibility.h"

// canonical asset data; consumers leave it unchanged and own playback state separately
struct GtsAnimationClipAsset
{
    std::string                    name;
    GtsHierarchyCompatibility      targetHierarchyCompatibility;
    float                          durationSeconds = 0.0f;
    std::vector<GtsAnimationTrack> tracks;
};
