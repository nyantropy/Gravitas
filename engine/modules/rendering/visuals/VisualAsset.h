#pragma once

#include <optional>

#include "AssetManifest.h"
#include "BoundsComponent.h"
#include "Entity.h"
#include "GtsModelHandle.h"
#include "MaterialReferenceHelpers.h"
#include "StaticMeshComponent.h"

class ECSWorld;
struct EcsControllerContext;
struct TransformComponent;

namespace gts::rendering
{
    class VisualAsset
    {
        public:
        VisualAsset(const EcsControllerContext& context,
                    const tools::AssetManifest& manifest,
                    const glm::vec4&            tint = glm::vec4{1.0f});

        void   preload(const EcsControllerContext& context) const;
        Entity instantiate(ECSWorld& world, const TransformComponent& transform) const;

        private:
        MaterialReferenceComponent materialReference(ECSWorld& world) const;

        StaticMeshComponent                      mesh;
        GtsModelHandle                           model;
        BoundsComponent                          bounds;
        std::optional<SurfaceMaterialDescriptor> overrideMaterial;
    };
} // namespace gts::rendering
