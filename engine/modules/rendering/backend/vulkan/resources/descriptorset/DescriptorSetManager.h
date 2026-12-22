#pragma once

#include <array>
#include <initializer_list>
#include <span>
#include <vector>
#include <cstdint>
#include <vulkan/vulkan.h>

#include "LightingFrameData.h"

class VulkanBackendContext;

// Creates 4 descriptor set layouts:
//   set 0 = camera/frame UBO (camera, light)  - VERTEX+FRAGMENT, UNIFORM_BUFFER
//   Binding 1 holds the wider point list and masks. Compute reads the camera and builds masks.
//   set 1 = object SSBO (array of ObjectData) - VERTEX, STORAGE_BUFFER
//   set 2 = material texture samplers         - FRAGMENT, COMBINED_IMAGE_SAMPLER
//   set 3 = environment IBL samplers          - FRAGMENT, COMBINED_IMAGE_SAMPLER
//
// Pools are fixed-size and never scale with object count.
class DescriptorSetManager
{
    public:
    static constexpr uint32_t MaterialTextureBindingCount    = 6;
    static constexpr uint32_t EnvironmentTextureBindingCount = 3 + gts::rendering::ShadowMapCount;

    explicit DescriptorSetManager(VulkanBackendContext& backendContext, uint32_t framesInFlight);

    ~DescriptorSetManager();
    DescriptorSetManager(const DescriptorSetManager&)            = delete;
    DescriptorSetManager& operator=(const DescriptorSetManager&) = delete;

    const std::array<VkDescriptorSetLayout, 4>& getDescriptorSetLayouts() const;

    // Frees camera UBO descriptor sets back to the UBO pool.
    // The pool must have been created with VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT.
    void freeUniformBufferSets(const std::vector<VkDescriptorSet>& sets);

    void freeSampledImageSets(const std::vector<VkDescriptorSet>& sets);

    // Allocates framesInFlight descriptor sets for a camera UBO (set 0).
    std::vector<VkDescriptorSet>
    allocateForCamera(std::span<const VkBuffer> uniforms, VkDeviceSize range, std::span<const VkBuffer> points);

    // Allocates framesInFlight descriptor sets for the single object SSBO (set 1).
    // Called once at startup; the same sets are reused for every draw every frame.
    std::vector<VkDescriptorSet> allocateForObjectSSBO(const std::vector<VkBuffer>& ssboBuffers,
                                                       VkDeviceSize                 bufferSize);

    std::vector<VkDescriptorSet>
    allocateForSampledImage(VkImageView imageView, VkSampler sampler, VkImageLayout imageLayout);

    std::vector<VkDescriptorSet> allocateForSampledImages(std::span<const VkDescriptorImageInfo> images);

    std::vector<VkDescriptorSet>
    allocateForEnvironmentTextures(const std::array<VkDescriptorImageInfo, EnvironmentTextureBindingCount>& images);

    private:
    VkDescriptorSetLayout createLayout(VkDescriptorType type, VkShaderStageFlags stages, uint32_t bindingCount);
    VkDescriptorSetLayout createLayout(std::span<const VkDescriptorSetLayoutBinding> bindings);
    VkDescriptorPool
    createPool(std::initializer_list<VkDescriptorPoolSize> sizes, uint32_t maxSets, VkDescriptorPoolCreateFlags flags);
    void                         releaseResources();
    void                         freeSets(VkDescriptorPool pool, const std::vector<VkDescriptorSet>& sets);
    std::vector<VkDescriptorSet> allocateSets(uint32_t layoutIndex, VkDescriptorPool pool);
    struct BufferBinding
    {
        VkDescriptorType          type;
        std::span<const VkBuffer> buffers;
        VkDeviceSize              range;
    };
    std::vector<VkDescriptorSet>
    allocateBufferSets(uint32_t layoutIndex, VkDescriptorPool pool, std::initializer_list<BufferBinding> bindings);
    std::vector<VkDescriptorSet> allocateImageSets(uint32_t layoutIndex, std::span<const VkDescriptorImageInfo> images);
    VulkanBackendContext&        backendContext;
    uint32_t                     framesInFlight;

    // [0] = camera UBO, [1] = object SSBO, [2] = material samplers, [3] = environment samplers
    std::array<VkDescriptorSetLayout, 4> descriptorSetLayouts{};

    VkDescriptorPool uboDescriptorPool     = VK_NULL_HANDLE; // camera UBOs — fixed: MAX_VIEWS * framesInFlight sets
    VkDescriptorPool ssboDescriptorPool    = VK_NULL_HANDLE; // object SSBO — fixed: framesInFlight sets
    VkDescriptorPool samplerDescriptorPool = VK_NULL_HANDLE; // textures — scales with unique texture count
};
