#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>
#include <vulkan/vulkan.h>

#include "GlmConfig.h"
#include "GraphicsConstants.h"
#include "VulkanSkinningBuffer.h"

class VulkanBackendContext;
class GtsRealizedGeometry;
struct GtsModelDraw;
struct GtsModelFrameData;

// Shared by all scene passes. Only the fenced frame's descriptors and weights may change.
class VulkanMorphBuffers
{
    public:
    explicit VulkanMorphBuffers(VulkanBackendContext& context);
    void
    prepare(uint32_t frame, VkDescriptorSet objects, const GtsModelFrameData& scene, const GtsModelFrameData* preview);
    glm::uvec2 append(const GtsModelDraw& draw);
    void       uploadWeights(uint32_t frame);

    private:
    struct Influence
    {
        uint32_t firstDelta;
        float    weight;
    };

    struct Mesh
    {
        std::weak_ptr<const GtsRealizedGeometry> geometry;
        uint32_t                                 firstDelta = 0;
    };

    struct Frame
    {
        std::shared_ptr<const VulkanSkinningBuffer> deltas;
        std::unique_ptr<VulkanSkinningBuffer>       weights;
    };

    VulkanBackendContext&                                      context;
    VkDeviceSize                                               maxBytes;
    std::unordered_map<const GtsRealizedGeometry*, Mesh>       meshes;
    std::shared_ptr<const VulkanSkinningBuffer>                deltas;
    std::vector<Influence>                                     influences;
    std::array<Frame, GraphicsConstants::MAX_FRAMES_IN_FLIGHT> frames;
};
