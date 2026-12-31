#include "MaterialAssetRealization.h"

#include "AssetSerializers.h"

namespace gts::rendering
{
    MaterialInstance MaterialAssetRealization::makeInstance(const MaterialAssetData&     asset,
                                                            MaterialDefinitionHandle     definition,
                                                            const std::filesystem::path& baseDirectory)
    {
        MaterialInstance instance;
        instance.sourceName       = asset.debugName;
        instance.definition       = definition;
        instance.baseColor        = asset.baseColor;
        instance.baseColorTexture = textureBinding(asset.baseColorTexture, TextureColorSpace::SRgb, baseDirectory);
        instance.metallicRoughnessTexture =
            textureBinding(asset.metallicRoughnessTexture, TextureColorSpace::Linear, baseDirectory);
        instance.normalTexture = textureBinding(asset.normalTexture, TextureColorSpace::Linear, baseDirectory);
        instance.ambientOcclusionTexture =
            textureBinding(asset.ambientOcclusionTexture, TextureColorSpace::Linear, baseDirectory);
        instance.emissiveTexture = textureBinding(asset.emissiveTexture, TextureColorSpace::SRgb, baseDirectory);
        instance.metallic        = asset.metallic;
        instance.toon.ramp       = textureBinding(asset.ramp, TextureColorSpace::SRgb, baseDirectory);
        instance.toon.rimColor   = asset.rimColor;
        instance.toon.rimPower   = asset.rimPower;
        instance.toon.bandOffset = asset.bandOffset;
        instance.toon.highlightThreshold = asset.highlightThreshold;
        instance.toon.highlightSoftness  = asset.highlightSoftness;
        instance.toon.highlightStrength  = asset.highlightStrength;

        instance.roughness                = asset.roughness;
        instance.normalScale              = asset.normalScale;
        instance.ambientOcclusionStrength = asset.ambientOcclusionStrength;
        instance.emissiveFactor           = asset.emissiveFactor;
        instance.emissiveStrength         = asset.emissiveStrength;
        instance.renderState              = asset.renderState;
        instance.vertexColorOnly          = asset.vertexColorOnly;
        return instance;
    }

    MaterialInstanceHandle MaterialAssetRealization::loadIntoRuntime(const std::filesystem::path& path,
                                                                     MaterialRuntime&             runtime,
                                                                     const glm::vec4&             tint,
                                                                     const bool                   unlit,
                                                                     std::string*                 error)
    {
        MaterialAssetData asset;
        if (!MaterialAssetSerializer::readFile(path, asset, error))
            return {};

        asset.baseColor *= tint;
        if (unlit)
            asset.shaderFamily = MaterialShaderFamily::Unlit;
        return createInstance(makeInstance(asset, {}, path.parent_path()), asset.shaderFamily, runtime);
    }

    MaterialInstanceHandle MaterialAssetRealization::createInstance(MaterialInstance     instance,
                                                                    MaterialShaderFamily family,
                                                                    MaterialRuntime&     runtime)
    {
        instance.definition = runtime.surfaceDefinition(family);
        return runtime.createInstance(instance);
    }

    MaterialTextureBinding MaterialAssetRealization::textureBinding(const AssetReference&        reference,
                                                                    TextureColorSpace            colorSpace,
                                                                    const std::filesystem::path& baseDirectory)
    {
        if (reference.logicalPath.empty())
            return MaterialTextureBinding::assetPath({}, colorSpace);

        std::filesystem::path texturePath(reference.logicalPath);
        if (!texturePath.is_absolute() && !baseDirectory.empty())
            texturePath = baseDirectory / texturePath;
        return MaterialTextureBinding::assetPath(texturePath.lexically_normal().generic_string(), colorSpace);
    }
} // namespace gts::rendering
