#include "EnvironmentResourceManager.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <stdexcept>
#include <utility>
#include <stb_image.h>
#include "DescriptorSetManager.h"
#include "EnvironmentImageData.h"
#include "GraphicsConstants.h"
#include "VulkanEnvironmentImage.h"

namespace gts::vulkan
{
    struct VulkanEnvironmentResources
    {
        explicit VulkanEnvironmentResources(DescriptorSetManager& descriptors) : descriptors(descriptors) {}
        ~VulkanEnvironmentResources()
        {
            descriptors.freeSampledImageSets(descriptorSets);
        }
        DescriptorSetManager&                   descriptors;
        std::unique_ptr<VulkanEnvironmentImage> radiance;
        std::unique_ptr<VulkanEnvironmentImage> irradiance;
        std::unique_ptr<VulkanEnvironmentImage> prefilteredSpecular;
        std::vector<VkDescriptorSet>            descriptorSets;
        std::string                             cacheKey;
    };

    namespace
    {
        constexpr uint32_t EnvironmentPreprocessVersion   = 1;
        constexpr uint32_t RadianceCubemapSize            = 128;
        constexpr uint32_t IrradianceCubemapSize          = 32;
        constexpr uint32_t PrefilteredSpecularCubemapSize = 128;
        constexpr uint32_t BrdfLutSize                    = 128;
        constexpr VkFormat EnvironmentHdrFormat           = VK_FORMAT_R32G32B32A32_SFLOAT;
        constexpr VkFormat EnvironmentBrdfFormat          = VK_FORMAT_R32G32B32A32_SFLOAT;
    } // namespace

    EnvironmentResourceManager::EnvironmentResourceManager(
        VulkanBackendContext&                                                    backendContext,
        DescriptorSetManager&                                                    descriptorSetManager,
        const std::array<VkDescriptorImageInfo, gts::rendering::ShadowMapCount>& shadowMaps)
        : backendContext(backendContext), descriptorSetManager(descriptorSetManager), shadowMaps(shadowMaps)
    {
    }

    const std::vector<VkDescriptorSet>*
    EnvironmentResourceManager::getEnvironmentDescriptorSets(const gts::rendering::EnvironmentFrameData& environment)
    {
        VulkanEnvironmentResources* resources = nullptr;
        if (environment.enabled && !environment.environmentPath.empty())
            resources = realizeEnvironment(environment.environmentPath);
        if (resources != nullptr)
            return &resources->descriptorSets;
        if (!fallback)
        {
            auto created        = std::make_unique<VulkanEnvironmentResources>(descriptorSetManager);
            created->cacheKey   = "builtin:fallback-environment:" + std::to_string(EnvironmentPreprocessVersion);
            created->radiance   = createCubemap(nullptr, EnvironmentImageKind::Radiance, RadianceCubemapSize, 1);
            created->irradiance = createCubemap(nullptr, EnvironmentImageKind::Irradiance, IrradianceCubemapSize, 1);
            created->prefilteredSpecular = createCubemap(nullptr,
                                                         EnvironmentImageKind::PrefilteredSpecular,
                                                         PrefilteredSpecularCubemapSize,
                                                         gts::rendering::EnvironmentPrefilterMipCount);
            created->descriptorSets      = allocateDescriptorSets(*created);
            fallback                     = std::move(created);
        }
        return &fallback->descriptorSets;
    }

    VulkanEnvironmentResources* EnvironmentResourceManager::realizeEnvironment(const std::string& authoredPath)
    {
        const std::string path = authoredPath.rfind("/textures/", 0) == 0
                                     ? GraphicsConstants::ENGINE_RESOURCES + authoredPath
                                     : authoredPath;
        const std::string cacheKey =
            std::to_string(EnvironmentPreprocessVersion) + ":radiance=" + std::to_string(RadianceCubemapSize) +
            ":irradiance=" + std::to_string(IrradianceCubemapSize) +
            ":prefilter=" + std::to_string(PrefilteredSpecularCubemapSize) +
            ":mips=" + std::to_string(gts::rendering::EnvironmentPrefilterMipCount) + ":path=" + path;
        if (const auto existing = cache.find(cacheKey); existing != cache.end())
            return existing->second.get();
        if (failedCacheKeys.contains(cacheKey))
            return nullptr;
        try
        {
            if (stbi_is_hdr(path.c_str()) == 0)
                throw std::runtime_error("environment source is not a Radiance HDR image: " + path);
            int                                                width = 0, height = 0, channels = 0;
            std::unique_ptr<float, decltype(&stbi_image_free)> pixels(
                stbi_loadf(path.c_str(), &width, &height, &channels, 4), stbi_image_free);
            if (!pixels || width <= 0 || height <= 0)
                throw std::runtime_error("failed to load HDR environment: " + path);
            HdrEquirectangularImage source;
            source.width  = static_cast<uint32_t>(width);
            source.height = static_cast<uint32_t>(height);
            source.pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height));
            for (size_t i = 0; i < source.pixels.size(); ++i)
                source.pixels[i] = {std::max(0.0f, pixels.get()[i * 4 + 0]),
                                    std::max(0.0f, pixels.get()[i * 4 + 1]),
                                    std::max(0.0f, pixels.get()[i * 4 + 2]),
                                    1.0f};
            auto resources        = std::make_unique<VulkanEnvironmentResources>(descriptorSetManager);
            resources->cacheKey   = cacheKey;
            resources->radiance   = createCubemap(&source, EnvironmentImageKind::Radiance, RadianceCubemapSize, 1);
            resources->irradiance = createCubemap(&source, EnvironmentImageKind::Irradiance, IrradianceCubemapSize, 1);
            resources->prefilteredSpecular = createCubemap(&source,
                                                           EnvironmentImageKind::PrefilteredSpecular,
                                                           PrefilteredSpecularCubemapSize,
                                                           gts::rendering::EnvironmentPrefilterMipCount);
            resources->descriptorSets      = allocateDescriptorSets(*resources);
            const auto [it, inserted]      = cache.emplace(cacheKey, std::move(resources));
            return it->second.get();
        }
        catch (const std::exception& ex)
        {
            std::fprintf(stderr, "Environment realization failed for '%s': %s\n", authoredPath.c_str(), ex.what());
            failedCacheKeys.insert(cacheKey);
            return nullptr;
        }
    }

    std::unique_ptr<VulkanEnvironmentImage> EnvironmentResourceManager::createCubemap(
        const HdrEquirectangularImage* source, EnvironmentImageKind kind, uint32_t size, uint32_t mipLevels)
    {
        return std::make_unique<VulkanEnvironmentImage>(backendContext,
                                                        size,
                                                        size,
                                                        gts::rendering::EnvironmentCubemapFaceCount,
                                                        mipLevels,
                                                        EnvironmentHdrFormat,
                                                        VK_IMAGE_VIEW_TYPE_CUBE,
                                                        VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT,
                                                        generateEnvironmentImageData(source, kind, size, mipLevels));
    }

    VulkanEnvironmentImage& EnvironmentResourceManager::sharedBrdfLut()
    {
        if (!brdfLut)
        {
            brdfLut = std::make_unique<VulkanEnvironmentImage>(
                backendContext,
                BrdfLutSize,
                BrdfLutSize,
                1,
                1,
                EnvironmentBrdfFormat,
                VK_IMAGE_VIEW_TYPE_2D,
                0,
                generateEnvironmentImageData(nullptr, EnvironmentImageKind::BrdfLut, BrdfLutSize, 1));
        }
        return *brdfLut;
    }

    std::vector<VkDescriptorSet>
    EnvironmentResourceManager::allocateDescriptorSets(VulkanEnvironmentResources& resources)
    {
        std::array<VkDescriptorImageInfo, DescriptorSetManager::EnvironmentTextureBindingCount> images{};
        images[0].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        images[0].imageView   = resources.irradiance->getImageView();
        images[0].sampler     = resources.irradiance->getSampler();
        images[1].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        images[1].imageView   = resources.prefilteredSpecular->getImageView();
        images[1].sampler     = resources.prefilteredSpecular->getSampler();
        images[2].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        images[2].imageView   = sharedBrdfLut().getImageView();
        images[2].sampler     = sharedBrdfLut().getSampler();
        std::copy(shadowMaps.begin(), shadowMaps.end(), images.begin() + 3);
        return descriptorSetManager.allocateForEnvironmentTextures(images);
    }
} // namespace gts::vulkan

namespace gts::vulkan
{
    EnvironmentResourceManager::~EnvironmentResourceManager()
    {
        cache.clear();
        fallback.reset();
    }
} // namespace gts::vulkan
