#include "GtsAnimationHierarchy.h"

#include "GtsHierarchyCompatibility.h"

bool areGtsHierarchiesCompatible(const GtsAnimationHierarchy& left, const GtsAnimationHierarchy& right)
{
    const auto a = makeGtsHierarchyCompatibility(left);
    const auto b = makeGtsHierarchyCompatibility(right);
    return a.succeeded() && b.succeeded() &&
           areGtsHierarchyCompatibilitiesEqual(*a.compatibility(), *b.compatibility());
}
