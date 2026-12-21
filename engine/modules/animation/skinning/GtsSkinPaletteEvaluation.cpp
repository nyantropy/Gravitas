#include "GtsSkinPaletteEvaluation.h"

#include <cstddef>
#include <utility>

#include "GtsModelValidationMath.h"

#include "GtsAnimationPose.h"
#include "GtsAnimationPoseValidation.h"
#include "GtsSkinBinding.h"
#include "GtsSkinBindingValidation.h"

using gts::model::validation_detail::hasFiniteElements;

GtsSkinPaletteEvaluationResult evaluateGtsSkinPalette(const GtsAnimationPose&      pose,
                                                      const GtsSkinBinding&        binding,
                                                      const GtsAnimationHierarchy& hierarchy)
{
    std::vector<GtsSkinPaletteEvaluationError> errors;
    for (const auto& error : validateGtsSkinBinding(binding, hierarchy).diagnostics)
        errors.push_back({error.code, error.message, "binding." + error.location});
    for (const auto& error : validateGtsAnimationPose(pose, hierarchy).diagnostics)
        errors.push_back({error.code, error.message, error.location});
    if (!errors.empty())
        return {std::nullopt, std::move(errors)};
    return evaluateGtsSkinMatrices(pose.modelTransforms, binding.joints);
}

GtsSkinPaletteEvaluationResult evaluateGtsSkinMatrices(std::span<const glm::mat4>           modelTransforms,
                                                       std::span<const GtsSkinJointBinding> joints)
{
    if (joints.empty())
        return {std::nullopt, {{"SKIN_JOINTS_EMPTY", "A binding requires at least one local joint slot.", "joints"}}};
    GtsSkinPalette palette;
    palette.matrices.reserve(joints.size());
    for (size_t slot = 0; slot < joints.size(); ++slot)
    {
        const auto& joint = joints[slot];
        if (joint.nodeIndex >= modelTransforms.size())
            return {std::nullopt,
                    {{"SKIN_NODE_OUT_OF_RANGE",
                      "Local slot mapping does not reference a supplied transform.",
                      "joints[" + std::to_string(slot) + "].nodeIndex"}}};
        const glm::mat4 matrix = modelTransforms[joint.nodeIndex] * joint.inverseBindMatrix;
        if (!hasFiniteElements(matrix))
            return {std::nullopt,
                    {{"SKIN_PALETTE_NONFINITE",
                      "Palette multiplication exceeded finite matrix storage.",
                      "slots[" + std::to_string(slot) + "].evaluationNodes[" + std::to_string(joint.nodeIndex) + "]"}}};
        palette.matrices.push_back(matrix);
    }
    return {std::move(palette), {}};
}

bool GtsSkinPaletteEvaluationResult::succeeded() const
{
    return evaluatedPalette.has_value();
}

const GtsSkinPalette* GtsSkinPaletteEvaluationResult::palette() const
{
    return evaluatedPalette ? &*evaluatedPalette : nullptr;
}

const std::vector<GtsSkinPaletteEvaluationError>& GtsSkinPaletteEvaluationResult::diagnostics() const
{
    return errors;
}

GtsSkinPaletteEvaluationResult::GtsSkinPaletteEvaluationResult(std::optional<GtsSkinPalette>              palette,
                                                               std::vector<GtsSkinPaletteEvaluationError> diagnostics)
    : evaluatedPalette(std::move(palette)), errors(std::move(diagnostics))
{
}
