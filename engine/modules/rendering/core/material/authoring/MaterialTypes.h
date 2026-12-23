#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "GlmConfig.h"
#include "TextureColorSpace.h"
#include "AssetMaterialTypes.h"
#include "ResourceTypes.h"
#include "MaterialInstanceHandle.h"

struct MaterialDefinitionHandle
{
    uint32_t id         = 0;
    uint32_t generation = 0;

    bool valid() const;
};

struct MaterialGpuHandle
{
    uint32_t id         = 0;
    uint32_t generation = 0;

    bool valid() const;
};

bool operator==(MaterialDefinitionHandle lhs, MaterialDefinitionHandle rhs);

bool operator!=(MaterialDefinitionHandle lhs, MaterialDefinitionHandle rhs);

bool operator==(MaterialGpuHandle lhs, MaterialGpuHandle rhs);

bool operator!=(MaterialGpuHandle lhs, MaterialGpuHandle rhs);

enum class RenderQueue
{
    Opaque,
    AlphaMasked,
    Transparent
};

enum class MaterialFeatureFlags : uint32_t
{
    None                        = 0,
    HasBaseColorTexture         = 1u << 0u,
    HasMetallicRoughnessTexture = 1u << 1u,
    HasNormalTexture            = 1u << 2u,
    HasAmbientOcclusionTexture  = 1u << 3u,
    HasEmissiveTexture          = 1u << 4u,
    ToonShading                 = 1u << 5u
};

MaterialFeatureFlags operator|(MaterialFeatureFlags lhs, MaterialFeatureFlags rhs);

MaterialFeatureFlags& operator|=(MaterialFeatureFlags& lhs, MaterialFeatureFlags rhs);

bool hasMaterialFeature(MaterialFeatureFlags flags, MaterialFeatureFlags feature);

MaterialFeatureFlags withoutMaterialFeature(MaterialFeatureFlags flags, MaterialFeatureFlags feature);

enum class MaterialTextureSource
{
    None,
    AssetPath,
    ResolvedTexture
};

struct MaterialDefinition
{
    MaterialShaderFamily shaderFamily = MaterialShaderFamily::StandardSurface;
};

struct MaterialTextureBinding
{
    MaterialTextureSource source = MaterialTextureSource::AssetPath;
    std::string           path;
    texture_id_type       resolvedTextureID = 0;
    TextureColorSpace     colorSpace        = TextureColorSpace::SRgb;

    static MaterialTextureBinding assetPath(std::string       texturePath,
                                            TextureColorSpace textureColorSpace = TextureColorSpace::SRgb);

    static MaterialTextureBinding dataAssetPath(std::string texturePath);

    static MaterialTextureBinding resolved(texture_id_type   textureID,
                                           TextureColorSpace textureColorSpace = TextureColorSpace::SRgb);
};

struct MaterialTextureIds
{
    texture_id_type baseColor         = 0;
    texture_id_type metallicRoughness = 0;
    texture_id_type normal            = 0;
    texture_id_type ambientOcclusion  = 0;
    texture_id_type emissive          = 0;
    texture_id_type toonRamp          = 0;
};

bool operator==(const MaterialTextureIds& lhs, const MaterialTextureIds& rhs);

bool operator!=(const MaterialTextureIds& lhs, const MaterialTextureIds& rhs);

TextureColorSpace textureColorSpaceForRole(MaterialTextureRole role);

const char* fallbackTextureNameForRole(MaterialTextureRole role);

bool materialTextureBindingPresent(const MaterialTextureBinding& binding);

inline constexpr float MaterialMinimumRoughness = 0.04f;

float sanitizeMaterialMetallic(float metallic);

float sanitizeMaterialRoughness(float roughness);

float sanitizeMaterialNormalScale(float normalScale);

float sanitizeMaterialAmbientOcclusionStrength(float strength);

glm::vec3 sanitizeMaterialEmissiveFactor(const glm::vec3& emissive);

float sanitizeMaterialEmissiveStrength(float strength);

struct ToonShading
{
    // A horizontal sRGB ramp enables toon shading on StandardSurface materials.
    MaterialTextureBinding ramp;
    glm::vec3              rimColor{0.0f};
    float                  rimPower           = 4.0f;
    float                  bandOffset         = 0.0f;
    float                  highlightThreshold = 0.97f;
    float                  highlightSoftness  = 0.015f;
    float                  highlightStrength  = 0.0f;
};

struct WaterSurface
{
    glm::vec2 flowVelocity{0.0f};
    float     displacement = 0.0f;
    float     turbulence   = 0.2f;
    glm::vec3 deepColor{0.01f, 0.08f, 0.12f};
    float     absorption = 1.0f;
    float     refraction = 0.012f;
    float     foam       = 0.0f;

    bool operator==(const WaterSurface&) const = default;
};

struct MaterialGpuParameters
{
    // StandardSurface base-color factor. The final base color multiplies this
    // by the base-color texture and vertex color.
    glm::vec4 baseColor = {1.0f, 1.0f, 1.0f, 1.0f};
    // x = metallic, y = perceptual roughness, z = normal scale,
    // w = ambient occlusion strength.
    glm::vec4 surfaceParameters = {0.0f, 1.0f, 1.0f, 1.0f};
    // xyz = emissive factor, w = emissive strength.
    glm::vec4 emissiveFactorStrength = {0.0f, 0.0f, 0.0f, 1.0f};

    glm::vec4 toonRim{};
    // x = band offset, y = highlight threshold, z = edge softness, w = strength.
    glm::vec4 toonHighlights{};

    bool operator==(const MaterialGpuParameters&) const = default;

    float metallic() const;

    float roughness() const;

    float normalScale() const;

    float ambientOcclusionStrength() const;

    glm::vec3 emissiveFactor() const;

    float emissiveStrength() const;
};

struct MaterialInstance
{
    MaterialDefinitionHandle definition;
    glm::vec4                baseColor                = {1.0f, 1.0f, 1.0f, 1.0f};
    MaterialTextureBinding   baseColorTexture         = MaterialTextureBinding::assetPath({});
    MaterialTextureBinding   metallicRoughnessTexture = MaterialTextureBinding::dataAssetPath({});
    MaterialTextureBinding   normalTexture            = MaterialTextureBinding::dataAssetPath({});
    MaterialTextureBinding   ambientOcclusionTexture  = MaterialTextureBinding::dataAssetPath({});
    MaterialTextureBinding   emissiveTexture          = MaterialTextureBinding::assetPath({});
    float                    metallic                 = 0.0f;
    float                    roughness                = 1.0f;
    float                    normalScale              = 1.0f;
    float                    ambientOcclusionStrength = 1.0f;
    glm::vec3                emissiveFactor           = {0.0f, 0.0f, 0.0f};
    float                    emissiveStrength         = 1.0f;
    MaterialRenderState      renderState{};
    bool                     vertexColorOnly = false;
    uint64_t                 version         = 1;
    ToonShading              toon{};
    WaterSurface             water{};
    std::string              sourceName;
};

struct MaterialVariantKey
{
    uint64_t value = 0;
};

bool operator==(MaterialVariantKey lhs, MaterialVariantKey rhs);

bool operator!=(MaterialVariantKey lhs, MaterialVariantKey rhs);

struct MaterialFrameState
{
    MaterialInstanceHandle instance;
    MaterialGpuHandle      gpuHandle;
    MaterialVariantKey     variantKey{};
    RenderQueue            renderQueue     = RenderQueue::Opaque;
    uint64_t               uploadedVersion = 0;
    MaterialShaderFamily   shaderFamily    = MaterialShaderFamily::StandardSurface;

    // Backend frame data owned by material state; render commands and object
    // uploads must not duplicate it.
    MaterialTextureIds    textures{};
    texture_id_type       baseColorTextureID = 0;
    MaterialFeatureFlags  featureFlags       = MaterialFeatureFlags::None;
    MaterialGpuParameters parameters{};
    MaterialRenderState   renderState{};
    bool                  vertexColorOnly = false;
    WaterSurface          water{};
};

struct MaterialGpuHandleHash
{
    std::size_t operator()(MaterialGpuHandle handle) const noexcept;
};

struct MaterialFrameData
{
    std::vector<MaterialFrameState> materials;

    void clear();

    void reserve(std::size_t count);

    const MaterialFrameState* find(MaterialGpuHandle handle) const;

    void upsert(const MaterialFrameState& material);

    private:
    std::unordered_map<MaterialGpuHandle, std::size_t, MaterialGpuHandleHash> materialIndexByGpuHandle;
};

RenderQueue renderQueueForAlphaMode(MaterialAlphaMode alphaMode);

MaterialAlphaMode alphaModeForBlendMode(MaterialBlendMode blendMode, float alpha, bool depthWrite);

namespace std
{
    template <> struct hash<MaterialDefinitionHandle>
    {
        std::size_t operator()(MaterialDefinitionHandle handle) const noexcept;
    };

    template <> struct hash<MaterialGpuHandle>
    {
        std::size_t operator()(MaterialGpuHandle handle) const noexcept;
    };
} // namespace std
