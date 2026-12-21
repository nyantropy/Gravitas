#pragma once

#include <cstdint>
#include <string>
#include <vulkan/vulkan.h>
#include "AssetTypes.h"
#include "TextureColorSpace.h"

class VulkanTextureUpload;
class VulkanBackendContext;

// Owns a sampled image. Its borrowed backend and submitted GPU uses must outlive it.
// The texture manager also keeps the upload service alive through image destruction.
class VulkanTexture
{
    public:
    // nearestFilter = true: NEAREST mag/min, no anisotropy, no mip blending.
    // Use for pixel-art / bitmap-font atlases that must not be blurred.
    VulkanTexture(VulkanBackendContext& backendContext,
                  VulkanTextureUpload&  upload,
                  const std::string&    path,
                  bool                  nearestFilter = false,
                  bool                  clampToEdge   = false,
                  TextureColorSpace     colorSpace    = TextureColorSpace::SRgb);
    VulkanTexture(VulkanBackendContext&                   backendContext,
                  VulkanTextureUpload&                    upload,
                  const gts::rendering::TextureAssetData& asset);
    ~VulkanTexture();
    VulkanTexture(const VulkanTexture&)            = delete;
    VulkanTexture& operator=(const VulkanTexture&) = delete;
    VkImageView    getTextureImageView() const;
    VkSampler      getTextureSampler() const;
    int            getWidth() const;
    int            getHeight() const;

    private:
    VulkanTextureUpload&  upload;
    void                  createTextureImage();
    void                  createTextureImageView();
    void                  createTextureSampler(const gts::rendering::TextureSamplerDesc& samplerDesc);
    void                  releaseResources();
    VulkanBackendContext& backendContext;
    VkFormat              textureFormat      = VK_FORMAT_R8G8B8A8_SRGB;
    uint32_t              mipLevels          = 1;
    int                   width              = 0;
    int                   height             = 0;
    VkImage               textureImage       = VK_NULL_HANDLE;
    VkDeviceMemory        textureImageMemory = VK_NULL_HANDLE;
    VkImageView           textureImageView   = VK_NULL_HANDLE;
    VkSampler             textureSampler     = VK_NULL_HANDLE;
};
