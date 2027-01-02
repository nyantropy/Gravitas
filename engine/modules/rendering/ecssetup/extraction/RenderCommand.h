#pragma once

#include <optional>
#include <array>
#include <cstdint>
#include <vector>

#include "GlmConfig.h"

#include "LightingFrameData.h"
#include "MaterialTypes.h"
#include "Appearance.h"
#include "ResourceTypes.h"

// Consumed by the renderer to produce one frame.
// All fields are value copies — no raw pointers into ECS component memory.
// objectSSBOSlot  : SSBO slot index assigned by a mesh binding system
// cameraViewID    : selects the camera UBO uploaded by the renderer this frame
struct SubmeshMaterialRuntimeBinding
{
    MaterialInstanceHandle material;
    MaterialGpuHandle      materialGpu;
    MaterialVariantKey     variantKey{};
    RenderQueue            renderQueue = RenderQueue::Opaque;

    gts::assets::PartStyle style{};

    bool valid() const;

    bool operator==(const SubmeshMaterialRuntimeBinding&) const = default;
};

struct RenderCommand
{
    mesh_id_type                               meshID         = 0;
    uint32_t                                   firstIndex     = 0;
    uint32_t                                   indexCount     = 0;
    ssbo_id_type                               objectSSBOSlot = 0;
    view_id_type                               cameraViewID   = 0;
    MaterialInstanceHandle                     material;
    MaterialGpuHandle                          materialGpu;
    MaterialVariantKey                         variantKey{};
    RenderQueue                                renderQueue = RenderQueue::Opaque;
    std::vector<SubmeshMaterialRuntimeBinding> submeshMaterials;
    uint64_t                                   sortKey     = 0;
    float                                      cameraDepth = 0;
    gts::assets::MaterialColorSource colorSource = gts::assets::MaterialColorSource::Combined;
};

struct ObjectUploadCommand
{
    ssbo_id_type objectSSBOSlot = 0;
    glm::mat4    modelMatrix    = glm::mat4(1.0f);
    glm::vec4    uvTransform    = {1.0f, 1.0f, 0.0f, 0.0f};
    glm::vec4    tint{1.0f};
};

struct ShadowCaster
{
    mesh_id_type meshID;
    ssbo_id_type objectSlot;
    uint64_t     geometryVersion;
    glm::mat4    modelMatrix;

    std::optional<size_t> submesh;

    bool operator==(const ShadowCaster&) const = default;
};

struct ShadowFace
{
    glm::mat4                 viewProjection{1.0f};
    std::vector<ShadowCaster> casters;

    bool operator==(const ShadowFace&) const = default;
};

struct CameraUploadCommand
{
    view_id_type                      cameraViewID        = 0;
    glm::mat4                         viewMatrix          = glm::mat4(1.0f);
    glm::mat4                         projMatrix          = glm::mat4(1.0f);
    glm::vec3                         cameraWorldPosition = {0.0f, 0.0f, 0.0f};
    glm::vec2 heightClip{-1.e30f,1.e30f};
    gts::rendering::LightingFrameData lighting            = gts::rendering::defaultLightingFrameData();
    // The spotlight uses one face in slot zero. Each point uses six faces in its own image.
    std::array<std::vector<ShadowFace>, gts::rendering::ShadowMapCount> shadowMaps;
};
