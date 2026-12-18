#include "GtsSkinPaletteEvaluation.h"

#include <cstddef>
#include <utility>

#include "GtsModelValidationMath.h"

#include "GtsSkeletonPose.h"
#include "GtsSkeletonPoseValidation.h"
#include "GtsSkinBinding.h"
#include "GtsSkinBindingValidation.h"

using gts::model::validation_detail::hasFiniteElements;

GtsSkinPaletteEvaluationResult
evaluateGtsSkinPalette(const GtsSkeletonPose& pose, const GtsSkinBinding& binding, const GtsSkeletonAsset& skeleton)
{
    std::vector<GtsSkinPaletteEvaluationError> errors;
    for (const auto& error : validateGtsSkinBinding(binding, skeleton).diagnostics)
        errors.push_back({error.code, error.message, "binding." + error.location});
    for (const auto& error : validateGtsSkeletonPose(pose, skeleton).diagnostics)
        errors.push_back({error.code, error.message, error.location});
    if (!errors.empty())
        return {std::nullopt, std::move(errors)};

    GtsSkinPalette palette;
    palette.matrices.reserve(binding.joints.size());
    for (size_t slot = 0; slot < binding.joints.size(); ++slot)
    {
        const auto&     joint  = binding.joints[slot];
        const glm::mat4 matrix = pose.modelTransforms[joint.skeletonNodeIndex] * joint.inverseBindMatrix;
        if (!hasFiniteElements(matrix))
            return {std::nullopt,
                    {{"SKIN_PALETTE_NONFINITE",
                      "Palette multiplication exceeded finite matrix storage.",
                      "slots[" + std::to_string(slot) + "].skeletonNodes[" + std::to_string(joint.skeletonNodeIndex) +
                          "]"}}};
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
