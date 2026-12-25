#pragma once

#include <vector>

#include "GtsModelDiagnostic.h"

struct GtsModelAsset;
struct GtsModelMesh;
struct GtsModelPrimitive;
struct GtsModelMaterial;
struct GtsSkinBinding;

// Absolute tolerance on the per-vertex sum across every bound Weights[n] set.
inline constexpr double GtsModelSkinWeightSumTolerance = 1e-4;

struct GtsModelValidationResult
{
    std::vector<GtsModelDiagnostic> diagnostics;

    bool isValid() const;
};

// missing streams must be omitted; present streams must be nonempty, correctly
// typed, finite, uniquely keyed, and match Position[0]s vertex count
// primitive validation checks geometry; asset validation also checks references
// and requires every node to belong to exactly one rooted, acyclic tree
[[nodiscard]] GtsModelValidationResult validateGtsModelPrimitive(const GtsModelPrimitive& primitive);
[[nodiscard]] GtsModelValidationResult validateGtsModelMorphLayout(const GtsModelMesh& mesh);
// checks appearance values and enums; image bounds and UV availability need the asset
[[nodiscard]] GtsModelValidationResult validateGtsModelMaterial(const GtsModelMaterial& material);
[[nodiscard]] GtsModelValidationResult validateGtsModelAsset(const GtsModelAsset& asset);

// Generic geometry plus bound influence validation. Binding validity is a separate skin-domain check.
[[nodiscard]] GtsModelValidationResult validateGtsModelPrimitiveSkin(const GtsModelPrimitive& primitive,
                                                                     const GtsSkinBinding&    binding);
