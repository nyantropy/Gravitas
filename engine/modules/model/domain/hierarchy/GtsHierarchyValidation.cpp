#include "GtsHierarchyValidation.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_set>
#include <variant>

#include "GtsAnimationHierarchy.h"
#include "GtsHierarchyCompatibility.h"

#include "GtsModelValidationMath.h"

using namespace gts::model::validation_detail;

namespace
{
    template <class Node> GtsHierarchyValidationResult validateNodes(const std::vector<Node>& nodes)
    {
        GtsHierarchyValidationResult result;
        if (nodes.empty())
            result.diagnostics.push_back(
                {"SKELETON_EMPTY", "A hierarchy requires at least one evaluation node.", "nodes"});
        if (nodes.size() > std::numeric_limits<uint32_t>::max())
            result.diagnostics.push_back(
                {"SKELETON_NODE_COUNT", "Node count exceeds the 32-bit index contract.", "nodes"});

        std::unordered_set<std::string_view> identifiers;
        identifiers.reserve(nodes.size());
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            const auto& node     = nodes[i];
            const auto  error    = [&](const char* code, const char* message, const char* field)
            {
                result.diagnostics.push_back({code, message, "nodes[" + std::to_string(i) + "]." + field});
            };
            if (node.id.value.empty())
                error("SKELETON_ID_EMPTY", "A node requires a nonempty stable local identifier.", "id");
            else if (!identifiers.insert(node.id.value).second)
                error("SKELETON_ID_DUPLICATE", "Stable local identifiers must be unique.", "id");

            if (node.parentIndex)
            {
                if (*node.parentIndex >= nodes.size())
                    error("SKELETON_PARENT_OUT_OF_RANGE", "Parent does not reference a hierarchy node.", "parentIndex");
                else if (*node.parentIndex >= i)
                    error("SKELETON_PARENT_ORDER",
                          "A parent must precede its child; self references and cycles are invalid.",
                          "parentIndex");
            }

            if (const auto* trs = std::get_if<GtsNodeTrs>(&node.defaultLocalTransform))
            {
                if (!hasFiniteComponents(trs->translation))
                    error("SKELETON_TRANSLATION_NONFINITE",
                          "Translation must be finite.",
                          "defaultLocalTransform.translation");
                if (!hasFiniteComponents(trs->rotation))
                    error("SKELETON_ROTATION_NONFINITE", "Rotation must be finite.", "defaultLocalTransform.rotation");
                else
                {
                    // matches the existing canonical import acceptance threshold;
                    // this is validity tolerance, never approximate compatibility
                    if (!hasUnitQuaternionMagnitude(trs->rotation))
                        error("SKELETON_ROTATION_NOT_UNIT",
                              "Rotation must have unit magnitude (squared-length tolerance 1e-4).",
                              "defaultLocalTransform.rotation");
                }
                if (!hasFiniteComponents(trs->scale))
                    error("SKELETON_SCALE_NONFINITE", "Scale must be finite.", "defaultLocalTransform.scale");
            }
            else if (const auto* matrix = std::get_if<glm::mat4>(&node.defaultLocalTransform))
            {
                if (!hasFiniteElements(*matrix))
                    error("SKELETON_MATRIX_NONFINITE", "Matrix elements must be finite.", "defaultLocalTransform");
                else if (!hasAffineBottomRow(*matrix))
                    error("SKELETON_MATRIX_NOT_AFFINE",
                          "Matrix bottom row must be [0, 0, 0, 1].",
                          "defaultLocalTransform");
            }
            else
                error("SKELETON_TRANSFORM_INVALID",
                      "Local transform must contain TRS or a matrix.",
                      "defaultLocalTransform");

            if (!hasFiniteValues(node.defaultMorphWeights))
                error("MORPH_WEIGHT_NONFINITE", "Default morph weights must be finite.", "defaultMorphWeights");
        }
        return result;
    }

} // namespace

GtsHierarchyValidationResult validateGtsAnimationHierarchy(const GtsAnimationHierarchy& hierarchy)
{
    return validateNodes(hierarchy.nodes);
}

GtsHierarchyValidationResult validateGtsHierarchyCompatibility(const GtsHierarchyCompatibility& compatibility)
{
    return validateNodes(compatibility.nodes());
}

bool GtsHierarchyValidationResult::isValid() const
{
    return diagnostics.empty();
}
