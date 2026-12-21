#include "GtsSkinBindingValidation.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "GtsSkinBinding.h"
#include "GtsAnimationHierarchy.h"
#include "GtsHierarchyValidation.h"

#include "GtsModelValidationMath.h"

using namespace gts::model::validation_detail;

GtsSkinBindingValidationResult validateGtsSkinBinding(const GtsSkinBinding& binding)
{
    GtsSkinBindingValidationResult result;
    for (const auto& error : validateGtsHierarchyCompatibility(binding.targetHierarchyCompatibility).diagnostics)
        result.diagnostics.push_back({"SKIN_TARGET_INVALID",
                                      error.code + ": " + error.message,
                                      "targetHierarchyCompatibility." + error.location});

    if (binding.joints.empty())
        result.diagnostics.push_back(
            {"SKIN_JOINTS_EMPTY", "A binding requires at least one local joint slot.", "joints"});
    if (binding.joints.size() > std::numeric_limits<uint32_t>::max())
        result.diagnostics.push_back(
            {"SKIN_JOINT_COUNT", "Joint slot count exceeds the 32-bit index contract.", "joints"});

    for (size_t i = 0; i < binding.joints.size(); ++i)
    {
        const auto& joint    = binding.joints[i];
        const auto  location = "joints[" + std::to_string(i) + "]";
        if (joint.nodeIndex == GtsSkinJointBinding::InvalidNodeIndex)
            result.diagnostics.push_back({"SKIN_NODE_UNASSIGNED",
                                          "A local slot requires an explicit hierarchy node mapping.",
                                          location + ".nodeIndex"});

        const auto& matrix = joint.inverseBindMatrix;
        if (!hasFiniteElements(matrix))
            result.diagnostics.push_back({"SKIN_INVERSE_BIND_NONFINITE",
                                          "Inverse-bind matrix elements must be finite.",
                                          location + ".inverseBindMatrix"});
        else if (!hasAffineBottomRow(matrix))
            result.diagnostics.push_back({"SKIN_INVERSE_BIND_NOT_AFFINE",
                                          "Inverse-bind matrix bottom row must be [0, 0, 0, 1].",
                                          location + ".inverseBindMatrix"});
    }
    return result;
}

GtsSkinBindingValidationResult validateGtsSkinBinding(const GtsSkinBinding&        binding,
                                                      const GtsAnimationHierarchy& hierarchy)
{
    auto       result  = validateGtsSkinBinding(binding);
    const auto derived = makeGtsHierarchyCompatibility(hierarchy);
    for (const auto& error : derived.diagnostics())
        result.diagnostics.push_back(
            {"SKIN_SKELETON_INVALID", error.code + ": " + error.message, "hierarchy." + error.location});
    // Structural errors are already reported with their locations. Compare only
    // valid contracts so malformed expectations are not called mismatches.
    if (derived.succeeded() && validateGtsHierarchyCompatibility(binding.targetHierarchyCompatibility).isValid() &&
        !areGtsHierarchyCompatibilitiesEqual(binding.targetHierarchyCompatibility, *derived.compatibility()))
        result.diagnostics.push_back({"SKIN_SKELETON_INCOMPATIBLE",
                                      "Supplied hierarchy does not match the exact target contract.",
                                      "hierarchy"});

    for (size_t i = 0; i < binding.joints.size(); ++i)
    {
        const auto index = binding.joints[i].nodeIndex;
        if (index != GtsSkinJointBinding::InvalidNodeIndex && index >= hierarchy.nodes.size())
            result.diagnostics.push_back({"SKIN_NODE_OUT_OF_RANGE",
                                          "Local slot mapping does not reference a supplied hierarchy node.",
                                          "joints[" + std::to_string(i) + "].nodeIndex"});
    }
    return result;
}

bool GtsSkinBindingValidationResult::isValid() const
{
    return diagnostics.empty();
}
