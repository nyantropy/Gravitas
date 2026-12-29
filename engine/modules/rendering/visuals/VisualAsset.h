#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <span>

#include "AssetManifest.h"
#include "BoundsComponent.h"
#include "Entity.h"
#include "GtsModelHandle.h"
#include "GtsModelRequest.h"
#include "MaterialReferenceHelpers.h"
#include "StaticMeshComponent.h"

class ECSWorld;
class GtsModelInstance;
struct EcsControllerContext;
struct TransformComponent;

namespace gts::rendering
{
    GtsModelHandle
    loadAssetModel(const EcsControllerContext& context, const std::string& manifestPath, GtsModelCapabilities required);
    GtsModelHandle loadAssetModel(const EcsControllerContext&  context,
                                  const assets::AssetManifest& manifest,
                                  GtsModelCapabilities         required);

    std::vector<assets::AppearancePart> visualParts(const ECSWorld& world, Entity entity);

    std::vector<assets::PartStyle> setVisualAppearance(ECSWorld& world, Entity entity,
                                                       std::span<const assets::AppearancePart> parts,
                                                       const assets::AssetAppearances& appearances,
                                                       const std::string& variant = {},
                                                       std::optional<assets::MaterialColorSource> preview = {});

    class VisualAsset
    {
        public:
        VisualAsset(const EcsControllerContext&  context,
                    const assets::AssetManifest& manifest,
                    const glm::vec4&             tint  = glm::vec4{1.0f},
                    bool                         unlit = false,
                    const std::string&           variant = {});

        void   preload(const EcsControllerContext& context) const;
        Entity instantiate(ECSWorld& world, const TransformComponent& transform) const;

        MaterialInstanceHandle sharedMeshMaterial(const EcsControllerContext& context,
                                                  std::string_view            sourceName) const;
        void                   applyMaterial(ECSWorld& world, Entity entity) const;

        private:
        void                       applyModelMaterial(ECSWorld& world, GtsModelInstance& instance) const;
        MaterialReferenceComponent materialReference(ECSWorld& world) const;

        assets::AssetAppearances                 appearances;
        std::string                              variantName;
        StaticMeshComponent                      mesh;
        GtsModelHandle                           model;
        glm::vec4                                modelTint{1.0f};
        BoundsComponent                          bounds;
        std::optional<SurfaceMaterialDescriptor> overrideMaterial;
    };
} // namespace gts::rendering
