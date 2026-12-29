#pragma once
#include "Appearance.h"

#include <array>
#include <map>
#include <memory>
#include "GtsModelFrameData.h"
#include "GraphicsConstants.h"

#include <cstddef>
#include <cstdint>
#include <tuple>
#include <utility>
#include <vector>
#include <vulkan/vulkan.h>
class VulkanBackendContext;
class DescriptorSetManager;
class RenderResourceManager;
class VulkanPipeline;
struct VulkanPipelineConfig;
class VulkanSkinningBuffer;
// Per-frame references survive until the corresponding fence is waited/reset.
class VulkanSkinnedSceneRenderer
{
    public:
    VulkanSkinnedSceneRenderer(VulkanBackendContext&, DescriptorSetManager&, RenderResourceManager&, VkRenderPass);
    ~VulkanSkinnedSceneRenderer();
    uint32_t prepare(const GtsModelFrameData&, uint32_t frame);
    void     recordShadow(
        VkCommandBuffer command, uint32_t frame, VkRenderPass pass, uint32_t face, const glm::mat4& viewProjection);
    void     record(VkCommandBuffer, uint32_t frame);
    uint32_t getDrawCalls() const;
    uint32_t getTriangleCount() const;
    bool     hasDraws(uint32_t frame) const;

    private:
    struct Geometry;
    struct Placement;
    struct Palette;
    uint32_t drawCalls = 0;
    uint32_t triangles = 0;
    struct Draw
    {
        std::shared_ptr<Geometry>  geometry;
        std::shared_ptr<Placement> placement;
        std::shared_ptr<Palette>   palette;
        MaterialFrameState         material;
        gts::assets::MaterialColorSource colorSource = gts::assets::MaterialColorSource::Combined;
        uint32_t                   primitive     = 0;
        VkBuffer                   clothBindings = VK_NULL_HANDLE;
        VkDescriptorSet            textureSet    = VK_NULL_HANDLE;
        bool                       cameraVisible = true;
        uint32_t                   shadowFaces   = 0;
    };
    void configureSkinning(VulkanPipelineConfig& config, const Draw& draw) const;
    void drawPrimitive(VkCommandBuffer command, VkPipelineLayout layout, uint32_t frame, const Draw& draw) const;
    std::array<std::unique_ptr<VulkanPipeline>, 2> shadowPipelines;
    using Key = std::pair<const void*, uint32_t>;
    VulkanBackendContext&                                                                   context;
    DescriptorSetManager&                                                                   descriptors;
    RenderResourceManager&                                                           resources;
    VkRenderPass                                                                     renderPass;
    std::array<view_id_type, GraphicsConstants::MAX_FRAMES_IN_FLIGHT>                cameras{};
    std::map<const GtsRealizedGeometry*, std::shared_ptr<Geometry>>                  geometries;
    std::map<Key, std::shared_ptr<Placement>>                                        placements;
    std::map<Key, std::shared_ptr<Palette>>                                          palettes;
    std::unique_ptr<VulkanSkinningBuffer>                                                   identityBinding;
    std::map<std::tuple<MaterialShaderFamily, bool, bool>, std::unique_ptr<VulkanPipeline>> pipelines;
    std::array<std::vector<Draw>, GraphicsConstants::MAX_FRAMES_IN_FLIGHT>           frames;
};
