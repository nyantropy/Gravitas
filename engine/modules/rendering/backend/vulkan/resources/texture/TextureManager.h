#pragma once

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <vulkan/vulkan.h>
#include "IUiResourceProvider.h"
#include "MaterialTypes.h"
#include "ResourceTypes.h"
#include "TextureColorSpace.h"
#include "TextureSampler.h"
#include "VulkanTextureUpload.h"

class VulkanBackendContext;
class DescriptorSetManager;
struct GtsDecodedImage;
struct TextureResource;

// manages texture loading, caching, and ID-based access, just like the mesh manager
// The borrowed backend/pool and submitted GPU uses must outlive these owned resources.
class TextureManager
{
    private:
    VulkanBackendContext&                                                 backendContext;
    DescriptorSetManager&                                                 descriptorSetManager;
    VulkanTextureUpload                                                   upload;
    std::unordered_map<std::string, texture_id_type>                      pathToID;
    std::unordered_map<texture_id_type, std::unique_ptr<TextureResource>> idToTexture;
    std::unordered_set<std::string>                                       sourceFallbackWarnings;
    struct TextureSetHash
    {
        std::size_t operator()(const MaterialTextureIds& textures) const noexcept;
    };
    std::unordered_map<MaterialTextureIds, std::vector<VkDescriptorSet>, TextureSetHash> materialTextureSets;
    using MemoryTextureKey =
        std::tuple<std::shared_ptr<const GtsDecodedImage>, TextureColorSpace, bool, gts::rendering::TextureSamplerDesc>;
    std::map<MemoryTextureKey, texture_id_type> memoryTextures;
    texture_id_type nextID = 1; // 0 = invalid

    public:
    TextureManager(VulkanBackendContext& backendContext, DescriptorSetManager& descriptorSetManager);

    ~TextureManager();
    void              releaseCompletedUpload();
    TextureDimensions getTextureDimensions(texture_id_type id) const;

    // Loads a texture if not already loaded; returns its unique ID.
    // nearestFilter = true requests NEAREST sampling (no anisotropy, no mip blending).
    // clampToEdge = true preserves filtering but clamps UVs for UI/atlas edges.
    // Sampler variants of the same path are cached independently.
    texture_id_type loadTexture(const std::string& path,
                                bool               nearestFilter = false,
                                bool               clampToEdge   = false,
                                TextureColorSpace  colorSpace    = TextureColorSpace::SRgb);

    texture_id_type loadMemoryTexture(std::shared_ptr<const GtsDecodedImage>    image,
                                      MaterialTextureRole                       role,
                                      const gts::rendering::TextureSamplerDesc& sampler);

    // Rebinding a key preserves its ID. The caller must finish GPU use of the previous image first.
    texture_id_type registerSampledImage(const std::string& key,
                                         VkImageView        imageView,
                                         VkSampler          sampler,
                                         VkImageLayout      imageLayout,
                                         int                width,
                                         int                height);

    void unregisterTexture(texture_id_type id);

    // Resolves an ID to an actual TextureResource (used by renderer).
    const TextureResource* getTexture(texture_id_type id) const;

    const std::vector<VkDescriptorSet>* getMaterialTextureDescriptorSets(const MaterialTextureIds& textures);

    private:
    texture_id_type registerTexture(std::unique_ptr<TextureResource> resource);
};
