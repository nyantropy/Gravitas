#include "MaterialGpuState.h"

bool operator==(const MaterialTextureCacheState& lhs, const MaterialTextureCacheState& rhs)
{
    return lhs.baseColorPath == rhs.baseColorPath && lhs.metallicRoughnessPath == rhs.metallicRoughnessPath &&
           lhs.normalPath == rhs.normalPath && lhs.ambientOcclusionPath == rhs.ambientOcclusionPath &&
           lhs.emissivePath == rhs.emissivePath && lhs.toonRampPath == rhs.toonRampPath &&
           lhs.baseColorColorSpace == rhs.baseColorColorSpace &&
           lhs.metallicRoughnessColorSpace == rhs.metallicRoughnessColorSpace &&
           lhs.normalColorSpace == rhs.normalColorSpace &&
           lhs.ambientOcclusionColorSpace == rhs.ambientOcclusionColorSpace &&
           lhs.emissiveColorSpace == rhs.emissiveColorSpace;
}

bool operator!=(const MaterialTextureCacheState& lhs, const MaterialTextureCacheState& rhs)
{
    return !(lhs == rhs);
}

MaterialFrameState makeMaterialFrameState(const MaterialGpuState& state)
{
    return MaterialFrameState{state.instance,
                              state.gpuHandle,
                              state.variantKey,
                              renderQueueForAlphaMode(state.renderState.alphaMode),
                              state.uploadedVersion,
                              state.shaderFamily,
                              state.textures,
                              state.baseColorTextureID,
                              state.featureFlags,
                              state.parameters,
                              state.renderState,
                              state.vertexColorOnly,
                              state.water};
}
