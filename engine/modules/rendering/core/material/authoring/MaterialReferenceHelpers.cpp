#include "MaterialReferenceHelpers.h"

#include <filesystem>
#include <stdexcept>
#include "MaterialAssetRealization.h"
#include "MaterialRuntime.h"
#include "SharedSurfaceMaterialCache.h"

namespace gts::rendering
{
    bool operator==(const SurfaceMaterialDescriptor& lhs, const SurfaceMaterialDescriptor& rhs)
    {
        return lhs.texturePath == rhs.texturePath && lhs.baseColor == rhs.baseColor && lhs.blendMode == rhs.blendMode &&
               lhs.doubleSided == rhs.doubleSided && lhs.vertexColorOnly == rhs.vertexColorOnly &&
               lhs.depthWrite == rhs.depthWrite && lhs.shaderFamily == rhs.shaderFamily &&
               (lhs.shaderFamily != MaterialShaderFamily::Water || lhs.water == rhs.water);
    }

    MaterialInstanceHandle createSurfaceMaterial(ECSWorld& world, const SurfaceMaterialDescriptor& descriptor)
    {
        auto& runtime = materialRuntime(world);
        if (std::filesystem::path(descriptor.texturePath).extension() == ".gmat")
        {
            if (descriptor.shaderFamily == MaterialShaderFamily::Water)
                throw std::invalid_argument("Water requires a flow texture, not a cooked material");
            std::string error;
            const auto  handle =
                MaterialAssetRealization::loadIntoRuntime(descriptor.texturePath,
                                                          runtime,
                                                          descriptor.baseColor,
                                                          descriptor.shaderFamily == MaterialShaderFamily::Unlit,
                                                          &error);
            if (!handle.valid())
                throw std::runtime_error("Failed to load cooked material asset '" + descriptor.texturePath +
                                         "': " + error);
            return handle;
        }

        MaterialInstance instance;
        instance.definition = runtime.surfaceDefinition(descriptor.shaderFamily);
        instance.baseColor = descriptor.baseColor;
        if (descriptor.shaderFamily == MaterialShaderFamily::Water)
        {
            instance.water         = descriptor.water;
            instance.normalTexture = MaterialTextureBinding::dataAssetPath(descriptor.texturePath);
        }
        else if (!descriptor.texturePath.empty())
            instance.baseColorTexture = MaterialTextureBinding::assetPath(descriptor.texturePath);
        instance.vertexColorOnly         = descriptor.vertexColorOnly;
        instance.renderState.doubleSided = descriptor.doubleSided;
        instance.renderState.depthWrite  = descriptor.depthWrite;
        instance.renderState.blendMode   = descriptor.blendMode;
        instance.renderState.alphaMode =
            alphaModeForBlendMode(descriptor.blendMode, descriptor.baseColor.a, descriptor.depthWrite);
        return runtime.createInstance(instance);
    }

    MaterialInstanceHandle getOrCreateSharedSurfaceMaterial(ECSWorld&                        world,
                                                            const SurfaceMaterialDescriptor& descriptor)
    {
        MaterialRuntime&            runtime = materialRuntime(world);
        SharedSurfaceMaterialCache& cache   = sharedSurfaceMaterialCache(world);
        const auto                  it      = cache.find(descriptor);
        if (it != cache.end() && runtime.isInstanceAlive(it->second))
            return it->second;

        const auto handle = createSurfaceMaterial(world, descriptor);
        cache[descriptor] = handle;
        return handle;
    }

    MaterialInstanceHandle
    getOrCreateSharedCookedMaterial(ECSWorld& world, const std::string& path, const glm::vec4& tint, const bool unlit)
    {
        SurfaceMaterialDescriptor material;
        material.texturePath = path;
        material.baseColor   = tint;
        if (unlit)
            material.shaderFamily = MaterialShaderFamily::Unlit;
        return getOrCreateSharedSurfaceMaterial(world, material);
    }

    MaterialReferenceComponent sharedSurfaceMaterialReference(ECSWorld&                        world,
                                                              const SurfaceMaterialDescriptor& descriptor)
    {
        return MaterialReferenceComponent{getOrCreateSharedSurfaceMaterial(world, descriptor)};
    }

} // namespace gts::rendering
