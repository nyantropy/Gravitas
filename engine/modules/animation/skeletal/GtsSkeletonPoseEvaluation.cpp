#include "GtsSkeletonPoseEvaluation.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <variant>

#include "GtsModelValidationMath.h"

#include <gtc/matrix_transform.hpp>

#include "GtsAnimationTrack.h"
#include "GtsAnimationClipAsset.h"
#include "GtsAnimationClipValidation.h"
#include "GtsSkeletonAsset.h"
#include "GtsSkeletonValidation.h"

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
            const double u2 = u * u;
            const double u3 = u2 * u;
            return (2 * u3 - 3 * u2 + 1) * p0 + (u3 - 2 * u2 + u) * dt * outTangent + (-2 * u3 + 3 * u2) * p1 +
                   (u3 - u2) * dt * inTangent;
        }
    } // namespace

} // namespace gts::animation::detail

namespace
{
    GtsSkeletonPose createDefaultLocalPose(const GtsSkeletonAsset& skeleton)
    {
        GtsSkeletonPose pose;
        // Both entry points validate the skeleton before constructing its pose.
        pose.skeletonCompatibility = *makeGtsSkeletonCompatibility(skeleton).compatibility();
        pose.localTransforms.reserve(skeleton.nodes.size());
        for (const auto& node : skeleton.nodes)
            pose.localTransforms.push_back(node.defaultLocalTransform);
        return pose;
    }

    std::optional<GtsSkeletonPoseEvaluationError> composePoseHierarchy(const GtsSkeletonAsset& skeleton,
                                                                       GtsSkeletonPose&        pose)
    {
        pose.modelTransforms.reserve(skeleton.nodes.size());
        for (size_t i = 0; i < skeleton.nodes.size(); ++i)
        {
            glm::mat4 local;
            if (const auto* trs = std::get_if<GtsSkeletonTrs>(&pose.localTransforms[i]))
                local = glm::translate(glm::mat4(1), trs->translation) * glm::mat4_cast(trs->rotation) *
                        glm::scale(glm::mat4(1), trs->scale);
            else
                local = std::get<glm::mat4>(pose.localTransforms[i]);
            const auto parent = skeleton.nodes[i].parentIndex;
            const auto model  = parent ? pose.modelTransforms[*parent] * local : local;
            if (!hasFiniteElements(local) || !hasFiniteElements(model))
                return GtsSkeletonPoseEvaluationError{"POSE_TRANSFORM_NONFINITE",
                                                      "Transform composition exceeded finite pose storage.",
                                                      "nodes[" + std::to_string(i) + "]"};
            pose.modelTransforms.push_back(model);
        }
        return std::nullopt;
    }
} // namespace

GtsSkeletonPoseEvaluationResult evaluateGtsDefaultPose(const GtsSkeletonAsset& skeleton)
{
    std::vector<GtsSkeletonPoseEvaluationError> errors;
    for (const auto& error : validateGtsSkeletonAsset(skeleton).diagnostics)
        errors.push_back({error.code, error.message, "skeleton." + error.location});
    if (!errors.empty())
        return {std::nullopt, std::move(errors)};
    auto pose = createDefaultLocalPose(skeleton);
    if (const auto error = composePoseHierarchy(skeleton, pose))
        return {std::nullopt, {*error}};
    return {std::move(pose), {}};
}

GtsSkeletonPoseEvaluationResult
evaluateGtsAnimationPose(const GtsSkeletonAsset& skeleton, const GtsAnimationClipAsset& clip, float timeSeconds)
{
    std::vector<GtsSkeletonPoseEvaluationError> errors;
    for (const auto& error : validateGtsAnimationClip(clip, skeleton).diagnostics)
        errors.push_back({error.code, error.message, error.location});
    if (!std::isfinite(timeSeconds) || timeSeconds < 0.0f || timeSeconds > clip.durationSeconds)
        errors.push_back({"POSE_TIME_INVALID", "Time must be finite and within [0, clip duration].", "timeSeconds"});
    if (!errors.empty())
        return {std::nullopt, std::move(errors)};

    auto pose = createDefaultLocalPose(skeleton);
    for (size_t i = 0; i < clip.tracks.size(); ++i)
    {
        using namespace gts::animation::detail;
        const auto& track = clip.tracks[i];
        const auto& times = track.timesSeconds;
        const auto  next  = std::lower_bound(times.begin(), times.end(), timeSeconds);
        // internal: caller has validated the complete clip and time domain
        // null means interpolation cannot produce a finite value/valid rotation
        // Clip and time validation above fulfills this precondition.
        std::optional<SampledValue> sampled;
        if (next == times.end())
            sampled = storedKeyValue(track, times.size() - 1);
        else if (next == times.begin() || *next == timeSeconds)
            sampled = storedKeyValue(track, static_cast<size_t>(next - times.begin()));
        else
        {
            const size_t right = static_cast<size_t>(next - times.begin());
            const size_t left  = right - 1;
            if (track.interpolation == GtsAnimationInterpolation::Step)
                sampled = storedKeyValue(track, left);
            else
            {
                // double intermediates avoid overflow in dt and in finite authored derivatives
                const double dt = static_cast<double>(times[right]) - times[left];
                const double u  = (static_cast<double>(timeSeconds) - times[left]) / dt;
                if (track.interpolation == GtsAnimationInterpolation::Linear)
                {
                    if (track.target == GtsAnimationTarget::Rotation)
                    {
                        const auto& values = std::get<std::vector<glm::quat>>(track.values);
                        const auto  a      = glm::normalize(glm::dquat(values[left]));
                        const auto  b      = glm::normalize(glm::dquat(values[right]));
                        // GLM slerp adjusts a temporary endpoint sign for the shortest arc
                        const auto rotation = glm::slerp(a, b, u);
                        sampled = normalizedRotationSample({rotation.x, rotation.y, rotation.z, rotation.w});
                    }
                    else
                    {
                        const auto& values = std::get<std::vector<glm::vec3>>(track.values);
                        sampled =
                            finiteVectorSample((1 - u) * glm::dvec3(values[left]) + u * glm::dvec3(values[right]));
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
                    sampled            = finiteVectorSample(interpolateHermite(glm::dvec3(a.value),
                                                                               glm::dvec3(a.outTangent),
                                                                               glm::dvec3(b.value),
                                                                               glm::dvec3(b.inTangent),
                                                                               u,
                                                                               dt));
                }
            }
        }
        if (!sampled)
            return {std::nullopt,
                    {{"POSE_SAMPLE_INVALID",
                      "Interpolation produced a nonfinite value or zero-length rotation.",
                      "tracks[" + std::to_string(i) + "]"}}};
        auto& local = std::get<GtsSkeletonTrs>(pose.localTransforms[track.skeletonNodeIndex]);
        switch (track.target)
        {
        case GtsAnimationTarget::Translation:
            local.translation = std::get<glm::vec3>(*sampled);
            break;
        case GtsAnimationTarget::Rotation:
            local.rotation = std::get<glm::quat>(*sampled);
            break;
        case GtsAnimationTarget::Scale:
            local.scale = std::get<glm::vec3>(*sampled);
            break;
        }
    }
    if (const auto error = composePoseHierarchy(skeleton, pose))
        return {std::nullopt, {*error}};
    return {std::move(pose), {}};
}

bool GtsSkeletonPoseEvaluationResult::succeeded() const
{
    return evaluatedPose.has_value();
}

const GtsSkeletonPose* GtsSkeletonPoseEvaluationResult::pose() const
{
    return evaluatedPose ? &*evaluatedPose : nullptr;
}

const std::vector<GtsSkeletonPoseEvaluationError>& GtsSkeletonPoseEvaluationResult::diagnostics() const
{
    return errors;
}

GtsSkeletonPoseEvaluationResult::GtsSkeletonPoseEvaluationResult(
    std::optional<GtsSkeletonPose> pose, std::vector<GtsSkeletonPoseEvaluationError> diagnostics)
    : evaluatedPose(std::move(pose)), errors(std::move(diagnostics))
{
}
