#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "GlmConfig.h"
#include "LightingFrameData.h"
#include "MaterialTypes.h"
#include "RenderCommand.h"
#include "ResourceTypes.h"

class VulkanSkinnedSceneRenderer;

struct VulkanRigidCaster
{
    mesh_id_type mesh;
    ssbo_id_type slot;
    uint32_t     firstIndex;
    uint32_t     indexCount;
    uint32_t     faces;
    glm::mat4    transform;
    bool         operator==(const VulkanRigidCaster&) const = default;
};

// Shared by the depth and color passes after the frame slot is available.
struct VulkanModelFrame
{
    std::vector<RenderCommand>                                                 commands;
    MaterialFrameData                                                          materials;
    std::array<std::vector<VulkanRigidCaster>, gts::rendering::ShadowMapCount> rigid;
    uint32_t                                                                   deformingFaces = 0;
    VulkanSkinnedSceneRenderer*                                                skinned        = nullptr;
};
