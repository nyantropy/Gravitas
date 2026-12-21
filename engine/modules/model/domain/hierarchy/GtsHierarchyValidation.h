#pragma once

#include <string>
#include <vector>

struct GtsAnimationHierarchy;
class GtsHierarchyCompatibility;

// validation reports errors only, in deterministic node/field order
struct GtsHierarchyValidationError
{
    std::string code;
    std::string message;
    std::string location;
};

struct GtsHierarchyValidationResult
{
    std::vector<GtsHierarchyValidationError> diagnostics;

    bool isValid() const;
};

// nonempty forest; every parent precedes its child, and validation never normalizes,
// decomposes, reorders, or otherwise mutates the asset
[[nodiscard]] GtsHierarchyValidationResult validateGtsAnimationHierarchy(const GtsAnimationHierarchy& hierarchy);
[[nodiscard]] GtsHierarchyValidationResult
validateGtsHierarchyCompatibility(const GtsHierarchyCompatibility& compatibility);
