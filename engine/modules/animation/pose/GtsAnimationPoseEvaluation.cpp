#include "GtsAnimationPoseEvaluation.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <variant>

#include "GtsModelValidationMath.h"

#include <gtc/matrix_transform.hpp>
#include <ext/vec1.hpp>
#include <gtx/spline.hpp>

#include "GtsAnimationTrack.h"
#include "GtsAnimationClipAsset.h"
#include "GtsAnimationClipValidation.h"
#include "GtsAnimationHierarchy.h"
#include "GtsHierarchyCompatibility.h"

using gts::model::validation_detail::hasFiniteElements;

namespace gts::animation::detail
{
    using SampledValue = std::variant<glm::vec3, glm::quat>;

    namespace
    {
        glm::dvec4 quaternionXyzwComponents(const glm::quat& q)
        {
            return {q.x, q.y, q.z, q.w};
        }

        std::optional<SampledValue> normalizedRotationSample(const glm::dvec4& value)
        {
            const double lengthSquared = glm::dot(value, value);
            if (!std::isfinite(lengthSquared) || lengthSquared <= 0.0)
                return std::nullopt;
            const auto unit = value / std::sqrt(lengthSquared);
            return glm::quat(static_cast<float>(unit.w),
                             static_cast<float>(unit.x),
                             static_cast<float>(unit.y),
                             static_cast<float>(unit.z));
        }

        std::optional<SampledValue> finiteVectorSample(const glm::dvec3& value)
        {
            for (glm::length_t c = 0; c < 3; ++c)
                if (!std::isfinite(value[c]) || std::abs(value[c]) > std::numeric_limits<float>::max())
                    return std::nullopt;
            return glm::vec3(value);
        }

        SampledValue storedKeyValue(const GtsAnimationTrack& track, size_t index)
        {
            if (track.interpolation == GtsAnimationInterpolation::CubicSpline)
            {
                if (track.target == GtsAnimationTarget::Rotation)
                    return std::get<std::vector<GtsAnimationCubicRotationKey>>(track.values)[index].value;
                return std::get<std::vector<GtsAnimationCubicVec3Key>>(track.values)[index].value;
            }
            if (track.target == GtsAnimationTarget::Rotation)
                return std::get<std::vector<glm::quat>>(track.values)[index];
            return std::get<std::vector<glm::vec3>>(track.values)[index];
        }

        template <class Vector>
        Vector interpolateHermite(
            const Vector& p0, const Vector& outTangent, const Vector& p1, const Vector& inTangent, double u, double dt)
        {
            return glm::hermite(p0, dt * outTangent, p1, dt * inTangent, u);
        }
    } // namespace

} // namespace gts::animation::detail

namespace
{
    GtsAnimationPose createDefaultLocalPose(const GtsAnimationHierarchy&     hierarchy,
                                            const GtsHierarchyCompatibility& compatibility)
    {
        GtsAnimationPose pose;
        // Both entry points validate the skeleton before constructing its pose.
        pose.hierarchyCompatibility = compatibility;
        pose.localTransforms.reserve(hierarchy.nodes.size());
        for (size_t i = 0; i < hierarchy.nodes.size(); ++i)
        {
            const auto& node = hierarchy.nodes[i];
            pose.localTransforms.push_back(node.defaultLocalTransform);
            if (!node.defaultMorphWeights.empty())
            {
                if (pose.morphWeights.empty())
                    pose.morphWeights.resize(hierarchy.nodes.size());
                pose.morphWeights[i] = node.defaultMorphWeights;
            }
        }
        return pose;
    }

    std::optional<GtsAnimationPoseEvaluationError> composePoseHierarchy(const GtsAnimationHierarchy& hierarchy,
                                                                        GtsAnimationPose&            pose)
    {
        pose.modelTransforms.reserve(hierarchy.nodes.size());
        for (size_t i = 0; i < hierarchy.nodes.size(); ++i)
        {
            glm::mat4 local;
            if (const auto* trs = std::get_if<GtsNodeTrs>(&pose.localTransforms[i]))
            {
                local = glm::mat4_cast(trs->rotation);
                if (trs->scale != glm::vec3(1.0f))
                    local = glm::scale(local, trs->scale);
                local[3] = glm::vec4(trs->translation, 1.0f);
            }
            else
                local = std::get<glm::mat4>(pose.localTransforms[i]);
            const auto parent = hierarchy.nodes[i].parentIndex;
            auto       model  = local;
            if (!hasFiniteElements(local) ||
                (parent && !gts::model::validation_detail::multiplyFinite(pose.modelTransforms[*parent], local, model)))
                return GtsAnimationPoseEvaluationError{"POSE_TRANSFORM_NONFINITE",
                                                       "Transform composition exceeded finite pose storage.",
                                                       "nodes[" + std::to_string(i) + "]"};
            pose.modelTransforms.push_back(model);
        }
        return std::nullopt;
    }
} // namespace

GtsAnimationPoseEvaluationResult evaluateGtsDefaultPose(const GtsAnimationHierarchy& hierarchy)
{
    std::vector<GtsAnimationPoseEvaluationError> errors;
    const auto                                   compatibility = makeGtsHierarchyCompatibility(hierarchy);
    for (const auto& error : compatibility.diagnostics())
        errors.push_back({error.code, error.message, "hierarchy." + error.location});
    if (!errors.empty())
        return {std::nullopt, std::move(errors)};
    auto pose = createDefaultLocalPose(hierarchy, *compatibility.compatibility());
    if (const auto error = composePoseHierarchy(hierarchy, pose))
        return {std::nullopt, {*error}};
    return {std::move(pose), {}};
}

GtsAnimationPoseEvaluationResult
evaluateGtsAnimationPose(const GtsAnimationHierarchy& hierarchy, const GtsAnimationClipAsset& clip, float timeSeconds)
{
    std::vector<GtsAnimationPoseEvaluationError> errors;
    for (const auto& error : validateGtsAnimationClip(clip, hierarchy).diagnostics)
        errors.push_back({error.code, error.message, error.location});
    if (!std::isfinite(timeSeconds) || timeSeconds < 0.0f || timeSeconds > clip.durationSeconds)
        errors.push_back({"POSE_TIME_INVALID", "Time must be finite and within [0, clip duration].", "timeSeconds"});
    if (!errors.empty())
        return {std::nullopt, std::move(errors)};
    return GtsAnimationPoseEvaluationResult::sample(hierarchy, clip, timeSeconds);
}

GtsAnimationPoseEvaluationResult GtsAnimationPoseEvaluationResult::sample(const GtsAnimationHierarchy& hierarchy,
                                                                          const GtsAnimationClipAsset& clip,
                                                                          float                        timeSeconds,
                                                                          const GtsAnimationPose*      source,
                                                                          float                        weight)
{
    auto pose = createDefaultLocalPose(hierarchy, clip.targetHierarchyCompatibility);
    for (size_t i = 0; i < clip.tracks.size(); ++i)
    {
        using namespace gts::animation::detail;
        const auto& track = clip.tracks[i];
        // internal: caller has validated the complete clip and time domain
        // null means interpolation cannot produce a finite value/valid rotation
        // Clip and time validation above fulfills this precondition.
        // Every track has a key. The last key also covers times beyond the track.
        const auto* times = track.timesSeconds.data();
        const auto* last  = times + (track.timesSeconds.size() - 1);
        size_t      right = static_cast<size_t>(std::lower_bound(times, last, timeSeconds) - times);
        size_t      left  = right;
        if (right > 0 && times[right] > timeSeconds)
        {
            --left;
            if (track.interpolation == GtsAnimationInterpolation::Step)
                right = left;
        }
        // double intermediates avoid overflow in dt and in finite authored derivatives
        const double dt = static_cast<double>(times[right]) - times[left];
        const double u  = left == right ? 0.0 : (static_cast<double>(timeSeconds) - times[left]) / dt;

        if (track.target == GtsAnimationTarget::MorphWeights)
        {
            auto&        weights = pose.morphWeights[track.nodeIndex];
            const auto&  values  = std::get<std::vector<float>>(track.values);
            const bool   cubic   = track.interpolation == GtsAnimationInterpolation::CubicSpline;
            const size_t width   = weights.size();
            const size_t stride  = cubic ? 3 * width : width;
            const size_t a       = left * stride + (cubic ? width : 0);
            const size_t b       = right * stride + (cubic ? width : 0);
            for (size_t j = 0; j < width; ++j)
            {
                double value = values[a + j];
                if (left != right && cubic)
                    value = interpolateHermite(glm::dvec1(value),
                                               glm::dvec1(values[a + width + j]),
                                               glm::dvec1(values[b + j]),
                                               glm::dvec1(values[b - width + j]),
                                               u,
                                               dt)
                                .x;
                else if (left != right)
                    value = std::lerp(value, static_cast<double>(values[b + j]), u);
                if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max())
                    return {std::nullopt,
                            {{"POSE_SAMPLE_INVALID",
                              "Morph interpolation exceeded finite storage.",
                              "tracks[" + std::to_string(i) + "]"}}};
                weights[j] = static_cast<float>(value);
            }
            continue;
        }

        std::optional<SampledValue> sampled;
        if (left == right)
            sampled = storedKeyValue(track, left);
        else if (track.interpolation == GtsAnimationInterpolation::Linear)
        {
            if (track.target == GtsAnimationTarget::Rotation)
            {
                const auto& values = std::get<std::vector<glm::quat>>(track.values);
                const auto  a      = glm::normalize(glm::dquat(values[left]));
                const auto  b      = glm::normalize(glm::dquat(values[right]));
                // GLM slerp adjusts a temporary endpoint sign for the shortest arc
                const auto rotation = glm::slerp(a, b, u);
                sampled             = normalizedRotationSample({rotation.x, rotation.y, rotation.z, rotation.w});
            }
            else
            {
                const auto& values = std::get<std::vector<glm::vec3>>(track.values);
                sampled = finiteVectorSample((1 - u) * glm::dvec3(values[left]) + u * glm::dvec3(values[right]));
            }
        }
        else if (track.target == GtsAnimationTarget::Rotation)
        {
            const auto& values = std::get<std::vector<GtsAnimationCubicRotationKey>>(track.values);
            const auto& a      = values[left];
            const auto& b      = values[right];
            // cubic signs and derivatives remain authored; only the result is normalized
            sampled = normalizedRotationSample(interpolateHermite(quaternionXyzwComponents(a.value),
                                                                  glm::dvec4(a.outTangent),
                                                                  quaternionXyzwComponents(b.value),
                                                                  glm::dvec4(b.inTangent),
                                                                  u,
                                                                  dt));
        }
        else
        {
            const auto& values = std::get<std::vector<GtsAnimationCubicVec3Key>>(track.values);
            const auto& a      = values[left];
            const auto& b      = values[right];
            sampled            = finiteVectorSample(interpolateHermite(
                glm::dvec3(a.value), glm::dvec3(a.outTangent), glm::dvec3(b.value), glm::dvec3(b.inTangent), u, dt));
        }
        if (!sampled)
            return {std::nullopt,
                    {{"POSE_SAMPLE_INVALID",
                      "Interpolation produced a nonfinite value or zero-length rotation.",
                      "tracks[" + std::to_string(i) + "]"}}};
        auto& local = std::get<GtsNodeTrs>(pose.localTransforms[track.nodeIndex]);
        if (track.target == GtsAnimationTarget::Rotation)
            local.rotation = std::get<glm::quat>(*sampled);
        else if (track.target == GtsAnimationTarget::Translation)
            local.translation = std::get<glm::vec3>(*sampled);
        else
            local.scale = std::get<glm::vec3>(*sampled);
    }
    // Include channels missing from the incoming clip so they return to their defaults smoothly.
    if (weight < 1)
    {
        for (size_t i = 0; i < pose.localTransforms.size(); ++i)
        {
            auto* local = std::get_if<GtsNodeTrs>(&pose.localTransforms[i]);
            if (!local)
                continue;
            const auto& from   = std::get<GtsNodeTrs>(source->localTransforms[i]);
            local->translation = glm::mix(from.translation, local->translation, weight);
            local->rotation    = glm::normalize(glm::slerp(from.rotation, local->rotation, weight));
            local->scale       = glm::mix(from.scale, local->scale, weight);
        }
        for (size_t i = 0; i < pose.morphWeights.size(); ++i)
            for (size_t j = 0; j < pose.morphWeights[i].size(); ++j)
            {
                auto& value = pose.morphWeights[i][j];
                value       = std::lerp(source->morphWeights[i][j], value, weight);
            }
    }
    if (const auto error = composePoseHierarchy(hierarchy, pose))
        return {std::nullopt, {*error}};
    return {std::move(pose), {}};
}

bool GtsAnimationPoseEvaluationResult::succeeded() const
{
    return evaluatedPose.has_value();
}

const GtsAnimationPose* GtsAnimationPoseEvaluationResult::pose() const
{
    return evaluatedPose ? &*evaluatedPose : nullptr;
}

const std::vector<GtsAnimationPoseEvaluationError>& GtsAnimationPoseEvaluationResult::diagnostics() const
{
    return errors;
}

GtsAnimationPoseEvaluationResult::GtsAnimationPoseEvaluationResult(
    std::optional<GtsAnimationPose> pose, std::vector<GtsAnimationPoseEvaluationError> diagnostics)
    : evaluatedPose(std::move(pose)), errors(std::move(diagnostics))
{
}
