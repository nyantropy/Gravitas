#include "MaterialTypes.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
    std::size_t hashMaterialHandleIdentity(std::uint32_t id, std::uint32_t generation) noexcept
    {
        const std::uint64_t identity = (static_cast<std::uint64_t>(id) << 32u) | generation;
        return std::hash<std::uint64_t>{}(identity);
    }
} // namespace

bool operator==(MaterialDefinitionHandle lhs, MaterialDefinitionHandle rhs)
{
    return lhs.id == rhs.id && lhs.generation == rhs.generation;
}

bool operator!=(MaterialDefinitionHandle lhs, MaterialDefinitionHandle rhs)
{
    return !(lhs == rhs);
}

bool operator==(MaterialGpuHandle lhs, MaterialGpuHandle rhs)
{
    return lhs.id == rhs.id && lhs.generation == rhs.generation;
}

bool operator!=(MaterialGpuHandle lhs, MaterialGpuHandle rhs)
{
    return !(lhs == rhs);
}

MaterialFeatureFlags operator|(MaterialFeatureFlags lhs, MaterialFeatureFlags rhs)
{
    return static_cast<MaterialFeatureFlags>(static_cast<uint32_t>(lhs) | static_cast<uint32_t>(rhs));
}

MaterialFeatureFlags& operator|=(MaterialFeatureFlags& lhs, MaterialFeatureFlags rhs)
{
    lhs = lhs | rhs;
    return lhs;
}

bool hasMaterialFeature(MaterialFeatureFlags flags, MaterialFeatureFlags feature)
{
    return (static_cast<uint32_t>(flags) & static_cast<uint32_t>(feature)) != 0u;
}

MaterialFeatureFlags withoutMaterialFeature(MaterialFeatureFlags flags, MaterialFeatureFlags feature)
{
    return static_cast<MaterialFeatureFlags>(static_cast<uint32_t>(flags) & ~static_cast<uint32_t>(feature));
}

bool operator==(const MaterialTextureIds& lhs, const MaterialTextureIds& rhs)
{
    return lhs.baseColor == rhs.baseColor && lhs.metallicRoughness == rhs.metallicRoughness &&
           lhs.normal == rhs.normal && lhs.ambientOcclusion == rhs.ambientOcclusion && lhs.emissive == rhs.emissive &&
           lhs.toonRamp == rhs.toonRamp;
}

bool operator!=(const MaterialTextureIds& lhs, const MaterialTextureIds& rhs)
{
    return !(lhs == rhs);
}

TextureColorSpace textureColorSpaceForRole(MaterialTextureRole role)
{
    switch (role)
    {
    case MaterialTextureRole::BaseColor:
    case MaterialTextureRole::ToonRamp:
    case MaterialTextureRole::Emissive:
        return TextureColorSpace::SRgb;
    case MaterialTextureRole::MetallicRoughness:
    case MaterialTextureRole::Normal:
    case MaterialTextureRole::AmbientOcclusion:
        return TextureColorSpace::Linear;
    }
    return TextureColorSpace::SRgb;
}

const char* fallbackTextureNameForRole(MaterialTextureRole role)
{
    switch (role)
    {
    case MaterialTextureRole::BaseColor:
    case MaterialTextureRole::ToonRamp:
        return "engine_pbr_base_white.png";
    case MaterialTextureRole::MetallicRoughness:
        return "engine_pbr_metallic_roughness_neutral.png";
    case MaterialTextureRole::Normal:
        return "engine_pbr_normal_flat.png";
    case MaterialTextureRole::AmbientOcclusion:
        return "engine_pbr_ao_white.png";
    case MaterialTextureRole::Emissive:
        return "engine_pbr_emissive_black.png";
    }
    return "engine_pbr_base_white.png";
}

bool materialTextureBindingPresent(const MaterialTextureBinding& binding)
{
    if (binding.source == MaterialTextureSource::ResolvedTexture)
        return binding.resolvedTextureID != 0;

    if (binding.source == MaterialTextureSource::AssetPath)
        return !binding.path.empty();

    return false;
}

float sanitizeMaterialMetallic(float metallic)
{
    if (!std::isfinite(metallic))
        return 0.0f;
    return std::clamp(metallic, 0.0f, 1.0f);
}

float sanitizeMaterialRoughness(float roughness)
{
    if (!std::isfinite(roughness))
        return 1.0f;
    return std::clamp(roughness, MaterialMinimumRoughness, 1.0f);
}

float sanitizeMaterialNormalScale(float normalScale)
{
    if (!std::isfinite(normalScale))
        return 1.0f;
    return normalScale;
}

float sanitizeMaterialAmbientOcclusionStrength(float strength)
{
    if (!std::isfinite(strength))
        return 1.0f;
    return std::clamp(strength, 0.0f, 1.0f);
}

glm::vec3 sanitizeMaterialEmissiveFactor(const glm::vec3& emissive)
{
    return {std::isfinite(emissive.x) ? std::max(0.0f, emissive.x) : 0.0f,
            std::isfinite(emissive.y) ? std::max(0.0f, emissive.y) : 0.0f,
            std::isfinite(emissive.z) ? std::max(0.0f, emissive.z) : 0.0f};
}

float sanitizeMaterialEmissiveStrength(float strength)
{
    if (!std::isfinite(strength))
        return 1.0f;
    return std::max(0.0f, strength);
}

bool operator==(MaterialVariantKey lhs, MaterialVariantKey rhs)
{
    return lhs.value == rhs.value;
}

bool operator!=(MaterialVariantKey lhs, MaterialVariantKey rhs)
{
    return !(lhs == rhs);
}

MaterialAlphaMode alphaModeForBlendMode(MaterialBlendMode blendMode, float alpha, bool depthWrite)
{
    if (blendMode == MaterialBlendMode::Additive)
        return MaterialAlphaMode::Blend;

    if (!depthWrite || alpha < 1.0f)
        return MaterialAlphaMode::Blend;

    return MaterialAlphaMode::Opaque;
}

bool MaterialDefinitionHandle::valid() const
{
    return id != 0;
}

bool MaterialGpuHandle::valid() const
{
    return id != 0;
}

MaterialTextureBinding MaterialTextureBinding::assetPath(std::string texturePath, TextureColorSpace textureColorSpace)
{
    MaterialTextureBinding binding;
    binding.source     = MaterialTextureSource::AssetPath;
    binding.path       = std::move(texturePath);
    binding.colorSpace = textureColorSpace;
    return binding;
}

MaterialTextureBinding MaterialTextureBinding::dataAssetPath(std::string texturePath)
{
    return assetPath(std::move(texturePath), TextureColorSpace::Linear);
}

MaterialTextureBinding MaterialTextureBinding::resolved(texture_id_type textureID, TextureColorSpace textureColorSpace)
{
    MaterialTextureBinding binding;
    binding.source            = MaterialTextureSource::ResolvedTexture;
    binding.resolvedTextureID = textureID;
    binding.colorSpace        = textureColorSpace;
    return binding;
}

float MaterialGpuParameters::metallic() const
{
    return surfaceParameters.x;
}

float MaterialGpuParameters::roughness() const
{
    return surfaceParameters.y;
}

float MaterialGpuParameters::normalScale() const
{
    return surfaceParameters.z;
}

float MaterialGpuParameters::ambientOcclusionStrength() const
{
    return surfaceParameters.w;
}

glm::vec3 MaterialGpuParameters::emissiveFactor() const
{
    return glm::vec3(emissiveFactorStrength);
}

float MaterialGpuParameters::emissiveStrength() const
{
    return emissiveFactorStrength.w;
}

void MaterialFrameData::clear()
{
    materials.clear();
    materialIndexByGpuHandle.clear();
}

void MaterialFrameData::reserve(std::size_t count)
{
    materials.reserve(count);
    materialIndexByGpuHandle.reserve(count);
}

const MaterialFrameState* MaterialFrameData::find(MaterialGpuHandle handle) const
{
    const auto it = materialIndexByGpuHandle.find(handle);
    if (it == materialIndexByGpuHandle.end() || it->second >= materials.size())
        return nullptr;

    const MaterialFrameState& material = materials[it->second];
    return material.gpuHandle == handle ? &material : nullptr;
}

void MaterialFrameData::upsert(const MaterialFrameState& material)
{
    const auto it = materialIndexByGpuHandle.find(material.gpuHandle);
    if (it != materialIndexByGpuHandle.end() && it->second < materials.size())
    {
        materials[it->second] = material;
        return;
    }

    materialIndexByGpuHandle[material.gpuHandle] = materials.size();
    materials.push_back(material);
}

std::size_t MaterialGpuHandleHash::operator()(MaterialGpuHandle handle) const noexcept
{
    return std::hash<MaterialGpuHandle>{}(handle);
}

std::size_t std::hash<MaterialDefinitionHandle>::operator()(MaterialDefinitionHandle handle) const noexcept
{
    return hashMaterialHandleIdentity(handle.id, handle.generation);
}

std::size_t std::hash<MaterialGpuHandle>::operator()(MaterialGpuHandle handle) const noexcept
{
    return hashMaterialHandleIdentity(handle.id, handle.generation);
}

RenderQueue renderQueueForAlphaMode(MaterialAlphaMode alphaMode)
{
    switch (alphaMode)
    {
    case MaterialAlphaMode::Opaque:
        return RenderQueue::Opaque;
    case MaterialAlphaMode::Mask:
        return RenderQueue::AlphaMasked;
    case MaterialAlphaMode::Blend:
        return RenderQueue::Transparent;
    }
    return RenderQueue::Opaque;
}
