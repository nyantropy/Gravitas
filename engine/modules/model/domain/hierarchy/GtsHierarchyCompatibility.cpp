#include "GtsHierarchyCompatibility.h"

#include <cstddef>
#include <memory>
#include <utility>
#include <variant>
#include <vector>

#include "GtsAnimationHierarchy.h"

#include "GtsHierarchyValidation.h"

namespace
{
    // bundled GLM equality differs between vectors and quaternions, as the domain
    // requires exact numeric component equality for every transform form
    template <class T> bool equalComponents(const T& left, const T& right)
    {
        for (glm::length_t i = 0; i < left.length(); ++i)
        {
            if (left[i] != right[i])
                return false;
        }
        return true;
    }
} // namespace

bool areGtsHierarchyCompatibilitiesEqual(const GtsHierarchyCompatibility& left, const GtsHierarchyCompatibility& right)
{
    if (!validateGtsHierarchyCompatibility(left).isValid() || !validateGtsHierarchyCompatibility(right).isValid())
        return false;
    if (left.nodes().size() != right.nodes().size())
        return false;

    for (size_t i = 0; i < left.nodes().size(); ++i)
    {
        const auto& a = left.nodes()[i];
        const auto& b = right.nodes()[i];
        if (a.id != b.id || a.parentIndex != b.parentIndex || a.defaultMorphWeights != b.defaultMorphWeights ||
            a.defaultLocalTransform.index() != b.defaultLocalTransform.index())
            return false;
        if (const auto* trs = std::get_if<GtsNodeTrs>(&a.defaultLocalTransform))
        {
            const auto& other = std::get<GtsNodeTrs>(b.defaultLocalTransform);
            if (!equalComponents(trs->translation, other.translation) ||
                !equalComponents(trs->rotation, other.rotation) || !equalComponents(trs->scale, other.scale))
                return false;
        }
        else
        {
            const auto& matrix = std::get<glm::mat4>(a.defaultLocalTransform);
            const auto& other  = std::get<glm::mat4>(b.defaultLocalTransform);
            for (glm::length_t column = 0; column < 4; ++column)
            {
                if (!equalComponents(matrix[column], other[column]))
                    return false;
            }
        }
    }
    return true;
}

GtsHierarchyCompatibilityResult makeGtsHierarchyCompatibility(const GtsAnimationHierarchy& hierarchy)
{
    GtsHierarchyCompatibilityResult result;
    result.validation = validateGtsAnimationHierarchy(hierarchy);
    if (!result.validation.isValid())
        return result;
    std::vector<GtsHierarchyCompatibilityNode> nodes;
    nodes.reserve(hierarchy.nodes.size());
    for (const auto& node : hierarchy.nodes)
        nodes.push_back({node.id, node.parentIndex, node.defaultLocalTransform, node.defaultMorphWeights});
    result.value.emplace(std::move(nodes));
    return result;
}

bool isGtsHierarchyCompatible(const GtsAnimationHierarchy& hierarchy, const GtsHierarchyCompatibility& expected)
{
    const auto derived = makeGtsHierarchyCompatibility(hierarchy);
    return derived.succeeded() && areGtsHierarchyCompatibilitiesEqual(*derived.compatibility(), expected);
}

const std::vector<GtsHierarchyCompatibilityNode>& GtsHierarchyCompatibility::nodes() const
{
    static const std::vector<GtsHierarchyCompatibilityNode> empty;
    return nodeContracts ? *nodeContracts : empty;
}

bool GtsHierarchyCompatibilityResult::succeeded() const
{
    return value.has_value();
}

const GtsHierarchyCompatibility* GtsHierarchyCompatibilityResult::compatibility() const
{
    return value ? &*value : nullptr;
}

const std::vector<GtsHierarchyValidationError>& GtsHierarchyCompatibilityResult::diagnostics() const
{
    return validation.diagnostics;
}

GtsHierarchyCompatibility::GtsHierarchyCompatibility(std::vector<GtsHierarchyCompatibilityNode> nodes)
    : nodeContracts(std::make_shared<const std::vector<GtsHierarchyCompatibilityNode>>(std::move(nodes)))
{
}
