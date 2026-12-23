#pragma once

#include <string>
#include "MaterialReferenceComponent.h"
#include "MaterialTypes.h"

class ECSWorld;

namespace gts::rendering
{
    struct SurfaceMaterialDescriptor
    {
        std::string          texturePath;
        glm::vec4            baseColor       = {1.0f, 1.0f, 1.0f, 1.0f};
        MaterialBlendMode    blendMode       = MaterialBlendMode::Alpha;
        bool                 doubleSided     = false;
        bool                 vertexColorOnly = false;
        bool                 depthWrite      = true;
        MaterialShaderFamily shaderFamily    = MaterialShaderFamily::StandardSurface;
        WaterSurface         water{};
    };

    bool                       operator==(const SurfaceMaterialDescriptor& lhs, const SurfaceMaterialDescriptor& rhs);
    MaterialInstanceHandle     createSurfaceMaterial(ECSWorld& world, const SurfaceMaterialDescriptor& descriptor);
    MaterialInstanceHandle     getOrCreateSharedSurfaceMaterial(ECSWorld&                        world,
                                                                const SurfaceMaterialDescriptor& descriptor);
    MaterialInstanceHandle     getOrCreateSharedCookedMaterial(ECSWorld&          world,
                                                               const std::string& path,
                                                               const glm::vec4&   tint  = glm::vec4(1.0f),
                                                               bool               unlit = false);
    MaterialReferenceComponent sharedSurfaceMaterialReference(ECSWorld&                        world,
                                                              const SurfaceMaterialDescriptor& descriptor);
} // namespace gts::rendering
