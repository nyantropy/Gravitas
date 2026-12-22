#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <vulkan/vulkan.h>

#include "LightingFrameData.h"

class VulkanBackendContext;
class DescriptorSetManager;
namespace gts::vulkan
{
    enum class EnvironmentImageKind;
    struct HdrEquirectangularImage;
    struct VulkanEnvironmentResources;
    class VulkanEnvironmentImage;
} // namespace gts::vulkan

namespace gts::vulkan
{
    class EnvironmentResourceManager
    {
        public:
        EnvironmentResourceManager(VulkanBackendContext& backendContext,
                                   DescriptorSetManager& descriptorSetManager,
                                   const std::array<VkDescriptorImageInfo, gts::rendering::ShadowMapCount>& shadowMaps);

        ~EnvironmentResourceManager();

        const std::vector<VkDescriptorSet>*
        getEnvironmentDescriptorSets(const gts::rendering::EnvironmentFrameData& environment);

        private:
        VulkanBackendContext&                                                   backendContext;
        DescriptorSetManager&                                                   descriptorSetManager;
        const std::array<VkDescriptorImageInfo, gts::rendering::ShadowMapCount> shadowMaps;

        std::unordered_map<std::string, std::unique_ptr<VulkanEnvironmentResources>> cache;
        std::unordered_set<std::string>                                              failedCacheKeys;
        std::unique_ptr<VulkanEnvironmentResources>                                  fallback;
        std::unique_ptr<VulkanEnvironmentImage>                                      brdfLut;

        VulkanEnvironmentResources* realizeEnvironment(const std::string& authoredPath);

        std::unique_ptr<VulkanEnvironmentImage> createCubemap(const HdrEquirectangularImage* source,
                                                              EnvironmentImageKind           kind,
                                                              uint32_t                       size,
                                                              uint32_t                       mipLevels);

        VulkanEnvironmentImage& sharedBrdfLut();

        std::vector<VkDescriptorSet> allocateDescriptorSets(VulkanEnvironmentResources& resources);
    };
} // namespace gts::vulkan
