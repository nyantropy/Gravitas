#pragma once

#include <string>
#include "MaterialTypes.h"

struct MaterialTextureCacheState
{
    std::string baseColorPath;
    std::string metallicRoughnessPath;
    std::string normalPath;
    std::string ambientOcclusionPath;
    std::string emissivePath;
    std::string toonRampPath;

    TextureColorSpace baseColorColorSpace         = TextureColorSpace::SRgb;
    TextureColorSpace metallicRoughnessColorSpace = TextureColorSpace::Linear;
    TextureColorSpace normalColorSpace            = TextureColorSpace::Linear;
    TextureColorSpace ambientOcclusionColorSpace  = TextureColorSpace::Linear;
    TextureColorSpace emissiveColorSpace          = TextureColorSpace::SRgb;
};

struct MaterialGpuState
{
    MaterialGpuHandle         gpuHandle;
    MaterialInstanceHandle    instance;
    uint64_t                  uploadedVersion = 0;
    MaterialShaderFamily      shaderFamily    = MaterialShaderFamily::StandardSurface;
    MaterialTextureIds        textures{};
    texture_id_type           baseColorTextureID = 0;
    MaterialTextureCacheState textureCache{};
    MaterialFeatureFlags      featureFlags = MaterialFeatureFlags::None;
    MaterialGpuParameters     parameters{};
    MaterialRenderState       renderState{};
    bool                      vertexColorOnly = false;
    MaterialVariantKey        variantKey{};
    WaterSurface              water{};
};

struct MaterialSyncResult
{
    // Optional runtime-owned borrow; reacquire after synchronization or destruction.
    MaterialGpuState* state            = nullptr;
    bool              changed          = false;
    bool              parameterChanged = false;
    bool              topologyChanged  = false;
};

bool operator==(const MaterialTextureCacheState& lhs, const MaterialTextureCacheState& rhs);

bool operator!=(const MaterialTextureCacheState& lhs, const MaterialTextureCacheState& rhs);

MaterialFrameState makeMaterialFrameState(const MaterialGpuState& state);
