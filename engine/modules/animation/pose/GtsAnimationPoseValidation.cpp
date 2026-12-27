#include "GtsAnimationPoseValidation.h"
#include "internal/PoseValidation.h"

#include <cstddef>
#include <string>

#include "GtsModelValidationMath.h"

#include <variant>

#include "GtsAnimationPose.h"
#include "GtsAnimationHierarchy.h"
#include "GtsHierarchyValidation.h"

using gts::model::validation_detail::hasAffineBottomRow;
using gts::model::validation_detail::hasFiniteComponents;
using gts::model::validation_detail::hasFiniteElements;
using gts::model::validation_detail::hasFiniteValues;
using gts::model::validation_detail::hasUnitQuaternionMagnitude;

namespace
{
    std::string poseLocation(const char* field, size_t index)
    {
        return std::string("pose.") + field + "[" + std::to_string(index) + "]";
    }

    void validatePoseMatrix(const glm::mat4&                  matrix,
                            const char*                       field,
                            size_t                            index,
                            GtsAnimationPoseValidationResult& result)
    {
        if (!hasFiniteElements(matrix))
        {
            result.diagnostics.push_back(
                {"POSE_MATRIX_NONFINITE", "Pose matrix elements must be finite.", poseLocation(field, index)});
            return;
        }
        if (!hasAffineBottomRow(matrix))
            result.diagnostics.push_back(
                {"POSE_MATRIX_NOT_AFFINE", "Pose matrix bottom row must be [0, 0, 0, 1].", poseLocation(field, index)});
    }
} // namespace

GtsAnimationPoseValidationResult validateGtsAnimationPose(const GtsAnimationPose&      pose,
                                                          const GtsAnimationHierarchy& hierarchy)
{
    GtsAnimationPoseValidationResult result;
    const auto                       expected = makeGtsHierarchyCompatibility(hierarchy);
    for (const auto& error : expected.diagnostics())
        result.diagnostics.push_back({error.code, error.message, "hierarchy." + error.location});
    const auto contractValidation = validateGtsHierarchyCompatibility(pose.hierarchyCompatibility);
    for (const auto& error : contractValidation.diagnostics)
        result.diagnostics.push_back({error.code, error.message, "pose.hierarchyCompatibility." + error.location});
    if (expected.succeeded() && contractValidation.isValid() &&
        !areGtsHierarchyCompatibilitiesEqual(pose.hierarchyCompatibility, *expected.compatibility()))
        result.diagnostics.push_back({"POSE_SKELETON_INCOMPATIBLE",
                                      "Pose does not use the supplied hierarchy's exact index contract.",
                                      "pose.hierarchyCompatibility"});
    gts::animation::detail::validatePoseValues(pose, hierarchy, result);
    return result;
}

void gts::animation::detail::validatePoseValues(const GtsAnimationPose&           pose,
                                                const GtsAnimationHierarchy&      hierarchy,
                                                GtsAnimationPoseValidationResult& result)
{
    if (pose.localTransforms.size() != hierarchy.nodes.size())
        result.diagnostics.push_back(
            {"POSE_LOCAL_COUNT", "Local transform count must equal hierarchy node count.", "pose.localTransforms"});
    if (pose.modelTransforms.size() != hierarchy.nodes.size())
        result.diagnostics.push_back(
            {"POSE_MODEL_COUNT", "Model transform count must equal hierarchy node count.", "pose.modelTransforms"});

    if (!pose.morphWeights.empty() && pose.morphWeights.size() != hierarchy.nodes.size())
        result.diagnostics.push_back(
            {"POSE_MORPH_NODE_COUNT", "Morph weights must follow hierarchy node order.", "pose.morphWeights"});
    for (size_t i = 0; i < hierarchy.nodes.size(); ++i)
    {
        const auto count = i < pose.morphWeights.size() ? pose.morphWeights[i].size() : 0;
        if (count != hierarchy.nodes[i].defaultMorphWeights.size())
            result.diagnostics.push_back({"POSE_MORPH_WEIGHT_COUNT",
                                          "Morph weights must match the node's target count.",
                                          poseLocation("morphWeights", i)});
        if (count && !hasFiniteValues(pose.morphWeights[i]))
            result.diagnostics.push_back(
                {"POSE_MORPH_NONFINITE", "Morph weights must be finite.", poseLocation("morphWeights", i)});
    }

    for (size_t i = 0; i < pose.localTransforms.size(); ++i)
    {
        const auto& local    = pose.localTransforms[i];
        if (i < hierarchy.nodes.size() && local.index() != hierarchy.nodes[i].defaultLocalTransform.index())
            result.diagnostics.push_back({"POSE_TRANSFORM_FORM",
                                          "Pose local transform must retain the hierarchy's TRS/matrix form.",
                                          poseLocation("localTransforms", i)});
        if (const auto* trs = std::get_if<GtsNodeTrs>(&local))
        {
            if (!hasFiniteComponents(trs->translation) || !hasFiniteComponents(trs->rotation) ||
                !hasFiniteComponents(trs->scale))
                result.diagnostics.push_back(
                    {"POSE_TRS_NONFINITE", "Pose TRS components must be finite.", poseLocation("localTransforms", i)});
            else if (!hasUnitQuaternionMagnitude(trs->rotation))
                result.diagnostics.push_back(
                    {"POSE_ROTATION_NOT_UNIT",
                     "Pose rotations must have unit magnitude (squared-length tolerance 1e-4).",
                     poseLocation("localTransforms", i)});
        }
        else if (const auto* matrix = std::get_if<glm::mat4>(&local))
            validatePoseMatrix(*matrix, "localTransforms", i, result);
        else
            result.diagnostics.push_back({"POSE_TRANSFORM_INVALID",
                                          "Pose local transform must contain TRS or a matrix.",
                                          poseLocation("localTransforms", i)});
    }
    for (size_t i = 0; i < pose.modelTransforms.size(); ++i)
        validatePoseMatrix(pose.modelTransforms[i], "modelTransforms", i, result);
}

bool GtsAnimationPoseValidationResult::isValid() const
{
    return diagnostics.empty();
}
