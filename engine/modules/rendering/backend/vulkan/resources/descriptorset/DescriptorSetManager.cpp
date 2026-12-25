#include "DescriptorSetManager.h"
#include <iostream>
#include <stdexcept>
#include "VulkanBackendContext.h"
#include "VulkanResult.h"

DescriptorSetManager::DescriptorSetManager(VulkanBackendContext& backendContext, uint32_t framesInFlight)
    : backendContext(backendContext), framesInFlight(framesInFlight)
{
    try
    {
        // set 0: camera UBO
        constexpr VkShaderStageFlags       lightingStages = VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;
        const VkDescriptorSetLayoutBinding cameraBindings[] = {
            {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | lightingStages, nullptr},
            {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, lightingStages, nullptr}};
        descriptorSetLayouts[0] = createLayout(cameraBindings);
        // set 1: object SSBO (storage buffer — replaces the old per-object UBO)
        // Object transforms, immutable morph deltas and frame-local weighted target offsets.
        descriptorSetLayouts[1] = createLayout(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_VERTEX_BIT, 3);
        // set 2: material texture samplers. Binding 0 is the base-color
        // sampler used by unlit, UI, and particle shaders.
        descriptorSetLayouts[2] = createLayout(
            VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, MaterialTextureBindingCount);
        // set 3: environment IBL samplers.
        descriptorSetLayouts[3] = createLayout(
            VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, EnvironmentTextureBindingCount);

        constexpr uint32_t MAX_VIEWS = 8; // max simultaneous render views (cameras)
        // Camera UBO pool — fixed: MAX_VIEWS sets per frame in flight
        // FREE_DESCRIPTOR_SET_BIT required to call vkFreeDescriptorSets on
        // individual camera views when a scene is reloaded mid-session.
        const uint32_t viewSets = framesInFlight * MAX_VIEWS;
        uboDescriptorPool =
            createPool({{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, viewSets}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, viewSets}},
                       viewSets,
                       VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT);
        // Object SSBO pool — fixed: one set per frame in flight, shared for all objects
        ssboDescriptorPool = createPool({{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 3 * framesInFlight}}, framesInFlight, 0);
        // Sampler pool — scales with unique texture/material/environment
        // descriptor sets, not object count.
        constexpr uint32_t MAX_TEXTURE_DESCRIPTOR_SETS = 512;
        samplerDescriptorPool = createPool({{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                             framesInFlight * MAX_TEXTURE_DESCRIPTOR_SETS *
                                                 (MaterialTextureBindingCount + EnvironmentTextureBindingCount)}},
                                           framesInFlight * MAX_TEXTURE_DESCRIPTOR_SETS,
                                           VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT);
    }
    catch (...)
    {
        releaseResources();
        throw;
    }
}

DescriptorSetManager::~DescriptorSetManager()
{
    releaseResources();
}

const std::array<VkDescriptorSetLayout, 4>& DescriptorSetManager::getDescriptorSetLayouts() const
{
    return descriptorSetLayouts;
}

void DescriptorSetManager::freeUniformBufferSets(const std::vector<VkDescriptorSet>& sets)
{
    freeSets(uboDescriptorPool, sets);
}

void DescriptorSetManager::freeSampledImageSets(const std::vector<VkDescriptorSet>& sets)
{
    freeSets(samplerDescriptorPool, sets);
}

std::vector<VkDescriptorSet> DescriptorSetManager::allocateForCamera(std::span<const VkBuffer> uniforms,
                                                                     VkDeviceSize              range,
                                                                     std::span<const VkBuffer> points)
{
    return allocateBufferSets(0,
                              uboDescriptorPool,
                              {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, uniforms, range},
                               {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, points, VK_WHOLE_SIZE}});
}

std::vector<VkDescriptorSet> DescriptorSetManager::allocateForObjectSSBO(const std::vector<VkBuffer>& buffers,
                                                                         VkDeviceSize                 range)
{
    // Vulkan requires valid descriptors even for zero iterations of the vertex shader's morph loop.
    // The first nonempty sample replaces bindings 1 and 2 for that fenced frame.
    const BufferBinding storage{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, buffers, range};
    return allocateBufferSets(1, ssboDescriptorPool, {storage, storage, storage});
}

std::vector<VkDescriptorSet>
DescriptorSetManager::allocateForSampledImage(VkImageView view, VkSampler sampler, VkImageLayout layout)
{
    const VkDescriptorImageInfo image{sampler, view, layout};
    return allocateForSampledImages(std::span(&image, 1));
}

std::vector<VkDescriptorSet>
DescriptorSetManager::allocateForSampledImages(std::span<const VkDescriptorImageInfo> images)
{
    if (images.empty() || images.size() > MaterialTextureBindingCount)
        throw std::invalid_argument("Invalid number of sampled image bindings");
    return allocateImageSets(2, images);
}

std::vector<VkDescriptorSet> DescriptorSetManager::allocateForEnvironmentTextures(
    const std::array<VkDescriptorImageInfo, EnvironmentTextureBindingCount>& images)
{
    return allocateImageSets(3, images);
}

void DescriptorSetManager::releaseResources()
{
    VkDevice device = backendContext.device();

    if (uboDescriptorPool != VK_NULL_HANDLE)
        vkDestroyDescriptorPool(device, uboDescriptorPool, nullptr);

    if (ssboDescriptorPool != VK_NULL_HANDLE)
        vkDestroyDescriptorPool(device, ssboDescriptorPool, nullptr);

    if (samplerDescriptorPool != VK_NULL_HANDLE)
        vkDestroyDescriptorPool(device, samplerDescriptorPool, nullptr);

    for (auto layout : descriptorSetLayouts)
        if (layout != VK_NULL_HANDLE)
            vkDestroyDescriptorSetLayout(device, layout, nullptr);
}

std::vector<VkDescriptorSet> DescriptorSetManager::allocateSets(uint32_t layoutIndex, VkDescriptorPool pool)
{
    std::vector<VkDescriptorSet>       sets(framesInFlight);
    std::vector<VkDescriptorSetLayout> layouts(framesInFlight, descriptorSetLayouts[layoutIndex]);
    VkDescriptorSetAllocateInfo        allocation{};
    allocation.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocation.descriptorPool     = pool;
    allocation.descriptorSetCount = framesInFlight;
    allocation.pSetLayouts        = layouts.data();
    requireVulkanSuccess(vkAllocateDescriptorSets(backendContext.device(), &allocation, sets.data()),
                         "failed to allocate resource descriptor sets");
    return sets;
}
void DescriptorSetManager::freeSets(VkDescriptorPool pool, const std::vector<VkDescriptorSet>& sets)
{
    if (sets.empty())
        return;
    const VkResult result =
        vkFreeDescriptorSets(backendContext.device(), pool, static_cast<uint32_t>(sets.size()), sets.data());
    if (result != VK_SUCCESS)
        std::cerr << "failed to free resource descriptor sets (VkResult " << result << ")\n";
}
std::vector<VkDescriptorSet> DescriptorSetManager::allocateBufferSets(uint32_t                             layoutIndex,
                                                                      VkDescriptorPool                     pool,
                                                                      std::initializer_list<BufferBinding> bindings)
{
    for (const auto& binding : bindings)
        if (binding.buffers.size() != framesInFlight)
            throw std::invalid_argument("Buffer descriptor count must match frames in flight");

    std::vector<VkDescriptorBufferInfo> infos(bindings.size());
    std::vector<VkWriteDescriptorSet>   writes(bindings.size());
    auto                                sets = allocateSets(layoutIndex, pool);
    for (uint32_t frame = 0; frame < framesInFlight; ++frame)
    {
        uint32_t index = 0;
        for (const auto& binding : bindings)
        {
            infos[index]          = {binding.buffers[frame], 0, binding.range};
            auto& write           = writes[index];
            write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            write.dstSet          = sets[frame];
            write.dstBinding      = index;
            write.descriptorType  = binding.type;
            write.descriptorCount = 1;
            write.pBufferInfo     = &infos[index];
            ++index;
        }
        vkUpdateDescriptorSets(backendContext.device(), index, writes.data(), 0, nullptr);
    }
    return sets;
}
std::vector<VkDescriptorSet> DescriptorSetManager::allocateImageSets(uint32_t                               layoutIndex,
                                                                     std::span<const VkDescriptorImageInfo> images)
{
    std::vector<VkWriteDescriptorSet> writes(images.size());
    auto                              sets = allocateSets(layoutIndex, samplerDescriptorPool);
    for (const VkDescriptorSet set : sets)
    {
        for (uint32_t binding = 0; binding < images.size(); ++binding)
        {
            auto& write           = writes[binding];
            write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            write.dstSet          = set;
            write.dstBinding      = binding;
            write.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            write.descriptorCount = 1;
            write.pImageInfo      = &images[binding];
        }
        vkUpdateDescriptorSets(
            backendContext.device(), static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
    }
    return sets;
}

VkDescriptorSetLayout
DescriptorSetManager::createLayout(VkDescriptorType type, VkShaderStageFlags stages, uint32_t bindingCount)
{
    std::vector<VkDescriptorSetLayoutBinding> bindings(bindingCount);
    for (uint32_t binding = 0; binding < bindingCount; ++binding)
    {
        bindings[binding].binding         = binding;
        bindings[binding].descriptorCount = 1;
        bindings[binding].descriptorType  = type;
        bindings[binding].stageFlags      = stages;
    }
    return createLayout(bindings);
}

VkDescriptorSetLayout DescriptorSetManager::createLayout(std::span<const VkDescriptorSetLayoutBinding> bindings)
{
    VkDescriptorSetLayoutCreateInfo info{};
    info.sType                   = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    info.bindingCount            = static_cast<uint32_t>(bindings.size());
    info.pBindings               = bindings.data();
    VkDescriptorSetLayout layout = VK_NULL_HANDLE;
    requireVulkanSuccess(vkCreateDescriptorSetLayout(backendContext.device(), &info, nullptr, &layout),
                         "failed to create resource descriptor layout");
    return layout;
}
VkDescriptorPool DescriptorSetManager::createPool(std::initializer_list<VkDescriptorPoolSize> sizes,
                                                  uint32_t                                    maxSets,
                                                  VkDescriptorPoolCreateFlags                 flags)
{
    VkDescriptorPoolCreateInfo info{};
    info.sType            = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    info.flags            = flags;
    info.poolSizeCount    = static_cast<uint32_t>(sizes.size());
    info.pPoolSizes       = sizes.begin();
    info.maxSets          = maxSets;
    VkDescriptorPool pool = VK_NULL_HANDLE;
    requireVulkanSuccess(vkCreateDescriptorPool(backendContext.device(), &info, nullptr, &pool),
                         "failed to create resource descriptor pool");
    return pool;
}
