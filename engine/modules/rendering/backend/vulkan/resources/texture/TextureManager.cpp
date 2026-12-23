#include "TextureManager.h"
#include <array>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>
#include "AssetSerializers.h"
#include "DescriptorSetManager.h"
#include "GtsImageDecode.h"
#include "RuntimeAssetPolicy.h"
#include "TextureResource.h"
#include "VulkanTexture.h"

TextureManager::TextureManager(VulkanBackendContext& backendContext, DescriptorSetManager& descriptorSetManager)
    : backendContext(backendContext), descriptorSetManager(descriptorSetManager), upload(backendContext)
{
}

void TextureManager::releaseCompletedUpload()
{
    upload.releaseIfComplete();
}

texture_id_type
TextureManager::loadTexture(const std::string& path, bool nearestFilter, bool clampToEdge, TextureColorSpace colorSpace)
{
    std::filesystem::path loadPath = path;
    if (!loadPath.empty() && !gts::assets::isCookedTextureAssetPath(loadPath) &&
        gts::assets::isRuntimeSourceTextureAssetPath(loadPath))
    {
        const std::filesystem::path requestedPath  = loadPath;
        const std::filesystem::path expectedCooked = gts::assets::expectedCookedTextureAssetPath(requestedPath);
        if (std::filesystem::exists(expectedCooked))
        {
            loadPath = expectedCooked;
        }
        else
        {

            if (!gts::assets::runtimeSourceAssetFallbackAllowed())
            {
                throw std::runtime_error(
                    "Cooked texture missing; runtime source image fallback is disabled. Source asset: " +
                    requestedPath.string() + " Expected cooked asset: " + expectedCooked.string() +
                    " Active policy: cooked-only");
            }

            if (!gts::assets::runtimeSourceTextureFallbackSupported(requestedPath))
            {
                throw std::runtime_error("Cooked texture missing and source image fallback is unsupported: " +
                                         requestedPath.string());
            }

            const std::string warningKey = requestedPath.lexically_normal().generic_string();
            if (sourceFallbackWarnings.insert(warningKey).second)
            {
                std::cerr << "warning [TEXTURE_RUNTIME_SOURCE_FALLBACK] Cooked texture missing; "
                          << "falling back to runtime source image decode. Source asset: " << requestedPath.string()
                          << " Expected cooked asset: " << expectedCooked.string()
                          << " Active policy: development-fallback. Run assetc import " << requestedPath.string()
                          << " --output "
                          << (expectedCooked.parent_path().empty() ? std::filesystem::path(".")
                                                                   : expectedCooked.parent_path())
                                 .string()
                          << '\n';
            }
        }
    }
    const bool        cookedTexture        = gts::assets::isCookedTextureAssetPath(loadPath);
    const bool        effectiveClampToEdge = nearestFilter || clampToEdge;
    const auto        identity             = std::filesystem::weakly_canonical(std::filesystem::absolute(loadPath));
    const std::string key = identity.generic_string() +
                            (cookedTexture ? ":gtex"
                                           : std::string(nearestFilter ? ":nearest" : ":linear") +
                                                 (effectiveClampToEdge ? ":clamp" : ":repeat") +
                                                 (colorSpace == TextureColorSpace::SRgb ? ":srgb" : ":linear-data"));

    auto it = pathToID.find(key);
    if (it != pathToID.end())
    {
        if (cookedTexture && idToTexture.at(it->second)->colorSpace != colorSpace)
            throw std::runtime_error("Cooked texture color space does not match material role: " + loadPath.string());
        return it->second;
    }

    auto resource = std::make_unique<TextureResource>();
    if (cookedTexture)
    {
        gts::rendering::TextureAssetData textureAsset;
        std::string                      error;
        if (!gts::rendering::TextureAssetSerializer::readFile(loadPath, textureAsset, &error))
            throw std::runtime_error("failed to load cooked texture asset: " + loadPath.string() + ": " + error);

        if (textureAsset.colorSpace != colorSpace)
            throw std::runtime_error("Cooked texture color space does not match material role: " + loadPath.string());
        resource->texture = std::make_unique<VulkanTexture>(backendContext, upload, textureAsset);

        resource->colorSpace = textureAsset.colorSpace;
    }
    else
    {
        resource->texture = std::make_unique<VulkanTexture>(
            backendContext, upload, loadPath.generic_string(), nearestFilter, clampToEdge, colorSpace);

        resource->colorSpace = colorSpace;
    }

    resource->cacheKey = key;
    return registerTexture(std::move(resource));
}

texture_id_type TextureManager::loadMemoryTexture(std::shared_ptr<const GtsDecodedImage> image,
                                                  TextureColorSpace                      colorSpace)
{
    if (!image || !image->width || !image->height ||
        uint64_t(image->width) * image->height * 4 != image->rgba8Pixels.size() ||
        image->rgba8Pixels.size() > std::numeric_limits<uint32_t>::max())
        throw std::runtime_error("Invalid memory texture image");
    const auto key = std::make_pair(image, colorSpace);
    if (auto it = memoryTextures.find(key); it != memoryTextures.end())
        return it->second;
    // Reuse the existing CPU texture upload description, without serialization or temporary files.
    gts::rendering::TextureAssetData asset;
    asset.width      = image->width;
    asset.height     = image->height;
    asset.mipCount   = 1;
    asset.colorSpace = colorSpace;
    asset.format     = colorSpace == TextureColorSpace::SRgb ? gts::rendering::TextureAssetFormat::RGBA8_SRgb
                                                             : gts::rendering::TextureAssetFormat::RGBA8_UNorm;
    asset.mips.push_back({image->width,
                          image->height,
                          image->width * 4,
                          static_cast<uint32_t>(image->rgba8Pixels.size()),
                          image->rgba8Pixels});
    auto resource        = std::make_unique<TextureResource>();
    resource->texture    = std::make_unique<VulkanTexture>(backendContext, upload, asset);
    resource->colorSpace = colorSpace;
    const auto id        = registerTexture(std::move(resource));
    memoryTextures.emplace(key, id);
    return id;
}

texture_id_type TextureManager::registerSampledImage(
    const std::string& key, VkImageView imageView, VkSampler sampler, VkImageLayout imageLayout, int width, int height)
{
    auto sets = descriptorSetManager.allocateForSampledImage(imageView, sampler, imageLayout);
    if (const auto existing = pathToID.find(key); existing != pathToID.end())
    {
        auto& resource = *idToTexture.at(existing->second);
        descriptorSetManager.freeSampledImageSets(resource.descriptorSets);
        resource.descriptorSets = std::move(sets);
        resource.width          = width;
        resource.height         = height;
        return resource.id;
    }

    auto resource            = std::make_unique<TextureResource>();
    resource->descriptorSets = std::move(sets);
    resource->width          = width;
    resource->height         = height;
    resource->cacheKey       = key;

    return registerTexture(std::move(resource));
}

void TextureManager::unregisterTexture(texture_id_type id)
{
    auto it = idToTexture.find(id);
    if (it == idToTexture.end())
        return;

    if (!it->second->descriptorSets.empty())
        descriptorSetManager.freeSampledImageSets(it->second->descriptorSets);

    if (!it->second->cacheKey.empty())
        pathToID.erase(it->second->cacheKey);

    std::erase_if(memoryTextures,
                  [id](const auto& entry)
                  {
                      return entry.second == id;
                  });
    idToTexture.erase(it);
}

const TextureResource* TextureManager::getTexture(texture_id_type id) const
{
    auto it = idToTexture.find(id);
    if (it != idToTexture.end())
        return it->second.get();
    return nullptr;
}

const std::vector<VkDescriptorSet>* TextureManager::getMaterialTextureDescriptorSets(const MaterialTextureIds& textures)
{
    const std::string key = std::to_string(textures.baseColor) + ":" + std::to_string(textures.metallicRoughness) +
                            ":" + std::to_string(textures.normal) + ":" + std::to_string(textures.ambientOcclusion) +
                            ":" + std::to_string(textures.emissive) + ":" + std::to_string(textures.toonRamp);
    auto              existing = materialTextureSets.find(key);
    if (existing != materialTextureSets.end())
        return &existing->second;

    std::array<const TextureResource*, DescriptorSetManager::MaterialTextureBindingCount> resources = {
        getTexture(textures.baseColor),
        getTexture(textures.metallicRoughness),
        getTexture(textures.normal),
        getTexture(textures.ambientOcclusion),
        getTexture(textures.emissive),
        getTexture(textures.toonRamp)};

    for (const TextureResource* texture : resources)
    {
        if (texture == nullptr || texture->texture == nullptr)
            return nullptr;
    }

    std::array<VkDescriptorImageInfo, DescriptorSetManager::MaterialTextureBindingCount> images{};
    for (size_t i = 0; i < resources.size(); ++i)
    {
        images[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        images[i].imageView   = resources[i]->texture->getTextureImageView();
        images[i].sampler     = resources[i]->texture->getTextureSampler();
    }

    auto [it, inserted] = materialTextureSets.emplace(key, descriptorSetManager.allocateForSampledImages(images));
    return &it->second;
}

TextureManager::~TextureManager()
{
    for (const auto& [key, sets] : materialTextureSets)
        descriptorSetManager.freeSampledImageSets(sets);
    for (const auto& [id, resource] : idToTexture)
        descriptorSetManager.freeSampledImageSets(resource->descriptorSets);
}
texture_id_type TextureManager::registerTexture(std::unique_ptr<TextureResource> resource)
{
    if (resource->texture)
    {
        resource->width  = resource->texture->getWidth();
        resource->height = resource->texture->getHeight();
        resource->descriptorSets =
            descriptorSetManager.allocateForSampledImage(resource->texture->getTextureImageView(),
                                                         resource->texture->getTextureSampler(),
                                                         VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    const texture_id_type id = nextID++;
    resource->id             = id;
    if (!resource->cacheKey.empty())
        pathToID[resource->cacheKey] = id;
    idToTexture[id] = std::move(resource);
    return id;
}
TextureDimensions TextureManager::getTextureDimensions(texture_id_type id) const
{
    const auto it = idToTexture.find(id);
    if (it == idToTexture.end())
        return {};
    return {it->second->width, it->second->height};
}
