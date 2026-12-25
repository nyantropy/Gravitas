#include "GtsAnimationClipValidation.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <type_traits>
#include <utility>

#include "GtsAnimationClipAsset.h"
#include "GtsAnimationHierarchy.h"
#include "GtsHierarchyValidation.h"

#include "GtsModelValidationMath.h"

using namespace gts::model::validation_detail;

namespace
{
    void
    validateAnimationKey(const glm::vec3& value, const std::string& location, GtsAnimationClipValidationResult& result)
    {
        if (!hasFiniteComponents(value))
            result.diagnostics.push_back({"ANIMATION_VALUE_NONFINITE", "Key value must be finite.", location});
    }

    void
    validateAnimationKey(const glm::quat& value, const std::string& location, GtsAnimationClipValidationResult& result)
    {
        if (!hasFiniteComponents(value))
        {
            result.diagnostics.push_back({"ANIMATION_VALUE_NONFINITE", "Rotation key must be finite.", location});
            return;
        }
        // same validity threshold as skeleton defaults; never normalize or change signs
        if (!hasUnitQuaternionMagnitude(value))
            result.diagnostics.push_back({"ANIMATION_ROTATION_NOT_UNIT",
                                          "Rotation key must have unit magnitude (squared-length tolerance 1e-4).",
                                          location});
    }

    template <class Key>
    void validateAnimationKey(const Key& key, const std::string& location, GtsAnimationClipValidationResult& result)
    {
        if (!hasFiniteComponents(key.inTangent))
            result.diagnostics.push_back(
                {"ANIMATION_TANGENT_NONFINITE", "Incoming derivative must be finite.", location + ".inTangent"});
        validateAnimationKey(key.value, location + ".value", result);
        if (!hasFiniteComponents(key.outTangent))
            result.diagnostics.push_back(
                {"ANIMATION_TANGENT_NONFINITE", "Outgoing derivative must be finite.", location + ".outTangent"});
    }

} // namespace

GtsAnimationClipValidationResult validateGtsAnimationClip(const GtsAnimationClipAsset& clip)
{
    GtsAnimationClipValidationResult result;
    for (const auto& error : validateGtsHierarchyCompatibility(clip.targetHierarchyCompatibility).diagnostics)
        result.diagnostics.push_back({"ANIMATION_TARGET_INVALID",
                                      error.code + ": " + error.message,
                                      "targetHierarchyCompatibility." + error.location});

    if (!std::isfinite(clip.durationSeconds) || clip.durationSeconds < 0.0f)
        result.diagnostics.push_back(
            {"ANIMATION_DURATION_INVALID", "Duration must be finite and nonnegative.", "durationSeconds"});
    if (clip.tracks.empty())
        result.diagnostics.push_back({"ANIMATION_TRACKS_EMPTY", "A clip requires at least one track.", "tracks"});

    const auto&                                       nodes = clip.targetHierarchyCompatibility.nodes();
    std::set<std::pair<uint32_t, GtsAnimationTarget>> targets;
    for (size_t i = 0; i < clip.tracks.size(); ++i)
    {
        const auto& track    = clip.tracks[i];
        const auto  location = "tracks[" + std::to_string(i) + "]";
        const auto  error    = [&](const char* code, const char* message, const char* field)
        {
            result.diagnostics.push_back({code, message, location + "." + field});
        };
        const bool morph = track.target == GtsAnimationTarget::MorphWeights;
        if (track.nodeIndex == GtsAnimationTrack::InvalidNodeIndex)
            error("ANIMATION_NODE_UNASSIGNED", "A track requires an explicit hierarchy node target.", "nodeIndex");
        else if (track.nodeIndex >= nodes.size())
            error("ANIMATION_NODE_OUT_OF_RANGE", "Track target is outside the compatibility contract.", "nodeIndex");
        else if (morph && nodes[track.nodeIndex].defaultMorphWeights.empty())
            error("ANIMATION_MORPH_TARGET_REQUIRED", "Weight tracks require a node with morph targets.", "nodeIndex");
        else if (!morph && !std::holds_alternative<GtsNodeTrs>(nodes[track.nodeIndex].defaultLocalTransform))
            error("ANIMATION_NODE_NOT_TRS",
                  "TRS tracks require a TRS default transform; matrices are not decomposed.",
                  "nodeIndex");

        bool validTarget = true;
        switch (track.target)
        {
        case GtsAnimationTarget::Translation:
        case GtsAnimationTarget::Rotation:
        case GtsAnimationTarget::Scale:
        case GtsAnimationTarget::MorphWeights:
            if (!targets.emplace(track.nodeIndex, track.target).second)
                error("ANIMATION_TRACK_DUPLICATE", "A node/property pair may have only one track.", "target");
            break;
        default:
            validTarget = false;
            error("ANIMATION_PROPERTY_INVALID", "Unknown animated property.", "target");
            break;
        }
        bool validInterpolation = true;
        switch (track.interpolation)
        {
        case GtsAnimationInterpolation::Step:
        case GtsAnimationInterpolation::Linear:
        case GtsAnimationInterpolation::CubicSpline:
            break;
        default:
            validInterpolation = false;
            error("ANIMATION_INTERPOLATION_INVALID", "Unknown interpolation mode.", "interpolation");
            break;
        }
        if (track.timesSeconds.empty())
            error("ANIMATION_KEYS_EMPTY", "A track requires at least one key time.", "timesSeconds");
        for (size_t k = 0; k < track.timesSeconds.size(); ++k)
        {
            const float time         = track.timesSeconds[k];
            const auto  timeLocation = location + ".timesSeconds[" + std::to_string(k) + "]";
            if (!std::isfinite(time) || time < 0.0f || time > clip.durationSeconds)
                result.diagnostics.push_back(
                    {"ANIMATION_TIME_INVALID", "Key time must be finite and within [0, duration].", timeLocation});
            if (k > 0 && time <= track.timesSeconds[k - 1])
                result.diagnostics.push_back(
                    {"ANIMATION_TIME_ORDER", "Key times must be strictly increasing.", timeLocation});
        }

        if (track.values.valueless_by_exception())
        {
            error("ANIMATION_VALUES_INVALID", "Track must contain typed key data.", "values");
            continue;
        }
        const bool cubic = track.interpolation == GtsAnimationInterpolation::CubicSpline;
        if (validTarget && validInterpolation)
        {
            bool matches;
            if (morph)
                matches = std::holds_alternative<std::vector<float>>(track.values);
            else if (track.target == GtsAnimationTarget::Rotation)
                matches = cubic ? std::holds_alternative<std::vector<GtsAnimationCubicRotationKey>>(track.values)
                                : std::holds_alternative<std::vector<glm::quat>>(track.values);
            else
                matches = cubic ? std::holds_alternative<std::vector<GtsAnimationCubicVec3Key>>(track.values)
                                : std::holds_alternative<std::vector<glm::vec3>>(track.values);
            if (!matches)
                error("ANIMATION_VALUES_TYPE",
                      "Key data must match the animated property and interpolation mode.",
                      "values");
        }
        std::visit(
            [&](const auto& values)
            {
                if constexpr (std::is_same_v<std::decay_t<decltype(values)>, std::vector<float>>)
                {
                    if (morph && track.nodeIndex < nodes.size())
                    {
                        const size_t width  = nodes[track.nodeIndex].defaultMorphWeights.size();
                        const size_t stride = cubic ? 3 * width : width;
                        if (stride && (values.size() % stride || values.size() / stride != track.timesSeconds.size()))
                            error("ANIMATION_KEY_COUNT", "Morph key count or target width does not match.", "values");
                    }
                    if (!hasFiniteValues(values))
                        error("ANIMATION_VALUE_NONFINITE", "Morph values and derivatives must be finite.", "values");
                }
                else
                {
                    if (values.size() != track.timesSeconds.size())
                        error("ANIMATION_KEY_COUNT",
                              "Each key time requires exactly one value or cubic triple.",
                              "values");
                    for (size_t k = 0; k < values.size(); ++k)
                        validateAnimationKey(values[k], location + ".values[" + std::to_string(k) + "]", result);
                }
            },
            track.values);
    }
    return result;
}

GtsAnimationClipValidationResult validateGtsAnimationClip(const GtsAnimationClipAsset& clip,
                                                          const GtsAnimationHierarchy& hierarchy)
{
    auto       result  = validateGtsAnimationClip(clip);
    const auto derived = makeGtsHierarchyCompatibility(hierarchy);
    for (const auto& error : derived.diagnostics())
        result.diagnostics.push_back(
            {"ANIMATION_SKELETON_INVALID", error.code + ": " + error.message, "hierarchy." + error.location});
    if (derived.succeeded() && validateGtsHierarchyCompatibility(clip.targetHierarchyCompatibility).isValid() &&
        !areGtsHierarchyCompatibilitiesEqual(clip.targetHierarchyCompatibility, *derived.compatibility()))
        result.diagnostics.push_back({"ANIMATION_SKELETON_INCOMPATIBLE",
                                      "Supplied hierarchy does not match the exact target contract.",
                                      "hierarchy"});

    for (size_t i = 0; i < clip.tracks.size(); ++i)
    {
        const auto index = clip.tracks[i].nodeIndex;
        if (index == GtsAnimationTrack::InvalidNodeIndex)
            continue;
        const auto location = "tracks[" + std::to_string(i) + "].nodeIndex";
        if (index >= hierarchy.nodes.size())
            result.diagnostics.push_back(
                {"ANIMATION_CONTEXT_NODE_OUT_OF_RANGE", "Track does not target a supplied hierarchy node.", location});
        else if (clip.tracks[i].target != GtsAnimationTarget::MorphWeights &&
                 !std::holds_alternative<GtsNodeTrs>(hierarchy.nodes[index].defaultLocalTransform))
            result.diagnostics.push_back({"ANIMATION_CONTEXT_NODE_NOT_TRS",
                                          "Supplied target node must have a TRS default transform.",
                                          location});
    }
    return result;
}

bool GtsAnimationClipValidationResult::isValid() const
{
    return diagnostics.empty();
}
