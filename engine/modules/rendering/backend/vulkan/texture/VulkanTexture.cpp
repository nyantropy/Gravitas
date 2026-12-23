#include "VulkanTexture.h"
#include "VulkanTextureUpload.h"

#include <algorithm>
#include <bit>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>
#include <stb_image.h>
#include "VulkanBackendContext.h"
#include "VulkanResult.h"
#include "MemoryUtil.h"

namespace
{
    VkFilter vkFilter(gts::rendering::TextureFilter filter)
    {
        return filter == gts::rendering::TextureFilter::Nearest ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
    }
    VkSamplerAddressMode vkAddressMode(gts::rendering::TextureAddressMode mode)
    {
        switch (mode)
        {
        case gts::rendering::TextureAddressMode::Repeat:
            return VK_SAMPLER_ADDRESS_MODE_REPEAT;
        case gts::rendering::TextureAddressMode::ClampToEdge:
            return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        case gts::rendering::TextureAddressMode::MirroredRepeat:
            return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
        }
        throw std::invalid_argument("Invalid texture address mode");
    }
} // namespace

VulkanTexture::VulkanTexture(VulkanBackendContext& backendContext,
                             VulkanTextureUpload&  upload,
                             const std::string&    path,
                             bool                  nearestFilter,
                             bool                  clampToEdge,
                             TextureColorSpace     colorSpace)
    : upload(upload), backendContext(backendContext),
      textureFormat(colorSpace == TextureColorSpace::SRgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM)
{
    int                                                  texWidth = 0, texHeight = 0, texChannels = 0;
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load(path.c_str(), &texWidth, &texHeight, &texChannels, STBI_rgb_alpha), stbi_image_free);
    if (!pixels || texWidth <= 0 || texHeight <= 0)
        throw std::runtime_error("failed to load texture image: " + path);
    width                   = texWidth;
    height                  = texHeight;
    const size_t texelCount = static_cast<size_t>(width) * static_cast<size_t>(height);
    if (texelCount > std::numeric_limits<size_t>::max() / 4)
        throw std::runtime_error("source texture is too large");
    // Grayscale font-atlas post-processing:
    // stbi_load expands a 1-channel (grayscale) PNG to RGBA with A=255 always.
    // The fragment shader discards on color.a < 0.1, so without this step the
    // black background would render as opaque black rather than transparent.
    // Solution: use the luminance value as alpha and set RGB to white so the
    // sampled colour is always white with variable opacity (black → transparent,
    // white → opaque white).  Only applied to pixel textures from a grayscale source.

    if (nearestFilter && texChannels == 1)
    {
        stbi_uc* p = pixels.get();
        for (size_t i = 0; i < texelCount; ++i, p += 4)
        {
            const stbi_uc lum = p[0]; // R == G == B == original gray value
            p[0]              = 255;
            p[1]              = 255;
            p[2]              = 255;
            p[3]              = lum; // alpha = luminance: black → 0 (transparent), white → 255
        }
    }
    gts::rendering::TextureSamplerDesc samplerDesc;
    samplerDesc.minFilter =
        nearestFilter ? gts::rendering::TextureFilter::Nearest : gts::rendering::TextureFilter::Linear;
    samplerDesc.magFilter = samplerDesc.minFilter;
    samplerDesc.mipmapMode =
        nearestFilter ? gts::rendering::TextureMipmapMode::Nearest : gts::rendering::TextureMipmapMode::Linear;
    samplerDesc.addressU      = (nearestFilter || clampToEdge) ? gts::rendering::TextureAddressMode::ClampToEdge
                                                               : gts::rendering::TextureAddressMode::Repeat;
    samplerDesc.addressV      = samplerDesc.addressU;
    samplerDesc.addressW      = samplerDesc.addressU;
    samplerDesc.maxAnisotropy = nearestFilter ? 1.0f : 0.0f;
    const VulkanTextureUpload::Mip mip{
        static_cast<uint32_t>(width), static_cast<uint32_t>(height), std::span(pixels.get(), texelCount * 4)};
    try
    {
        createTextureImage();
        createTextureImageView();
        createTextureSampler(samplerDesc);
        upload.submit(textureImage, std::span(&mip, 1));
    }
    catch (...)
    {
        releaseResources();
        throw;
    }
}

VulkanTexture::VulkanTexture(VulkanBackendContext&                   backendContext,
                             VulkanTextureUpload&                    upload,
                             const gts::rendering::TextureAssetData& asset)
    : upload(upload), backendContext(backendContext), mipLevels(asset.mipCount)
{
    if (asset.width == 0 || asset.height == 0 || asset.width > static_cast<uint32_t>(std::numeric_limits<int>::max()) ||
        asset.height > static_cast<uint32_t>(std::numeric_limits<int>::max()) || asset.mipCount == 0 ||
        asset.mips.size() != asset.mipCount ||
        asset.mipCount > static_cast<uint32_t>(std::bit_width(std::max(asset.width, asset.height))))
        throw std::runtime_error("invalid cooked texture asset");
    switch (asset.format)
    {
    case gts::rendering::TextureAssetFormat::RGBA8_SRgb:
        textureFormat = VK_FORMAT_R8G8B8A8_SRGB;
        break;
    case gts::rendering::TextureAssetFormat::RGBA8_UNorm:
        textureFormat = VK_FORMAT_R8G8B8A8_UNORM;
        break;
    default:
        throw std::runtime_error("unsupported cooked texture format");
    }
    width  = static_cast<int>(asset.width);
    height = static_cast<int>(asset.height);
    std::vector<VulkanTextureUpload::Mip> mips;
    mips.reserve(asset.mips.size());
    for (uint32_t level = 0; level < mipLevels; ++level)
    {
        const auto& mip = asset.mips[level];
        if (mip.width != std::max(1u, asset.width >> level) || mip.height != std::max(1u, asset.height >> level) ||
            static_cast<uint64_t>(mip.width) * mip.height * 4u != mip.bytes.size())
            throw std::runtime_error("invalid cooked texture mip payload");
        mips.push_back({mip.width, mip.height, mip.bytes});
    }
    try
    {
        createTextureImage();
        createTextureImageView();
        createTextureSampler(asset.defaultSampler);
        upload.submit(textureImage, mips);
    }
    catch (...)
    {
        releaseResources();
        throw;
    }
}

VulkanTexture::~VulkanTexture()
{
    releaseResources();
}
void VulkanTexture::releaseResources()
{
    upload.beforeDestroyImage(textureImage);
    vkDestroySampler(backendContext.device(), textureSampler, nullptr);
    vkDestroyImageView(backendContext.device(), textureImageView, nullptr);
    vkDestroyImage(backendContext.device(), textureImage, nullptr);
    vkFreeMemory(backendContext.device(), textureImageMemory, nullptr);
}
VkImageView VulkanTexture::getTextureImageView() const
{
    return textureImageView;
}
VkSampler VulkanTexture::getTextureSampler() const
{
    return textureSampler;
}
int VulkanTexture::getWidth() const
{
    return width;
}
int VulkanTexture::getHeight() const
{
    return height;
}

void VulkanTexture::createTextureImageView()
{
    VkImageViewCreateInfo info{};
    info.sType                       = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    info.image                       = textureImage;
    info.viewType                    = VK_IMAGE_VIEW_TYPE_2D;
    info.format                      = textureFormat;
    info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    info.subresourceRange.levelCount = mipLevels;
    info.subresourceRange.layerCount = 1;
    requireVulkanSuccess(vkCreateImageView(backendContext.device(), &info, nullptr, &textureImageView),
                         "failed to create texture image view");
}
void VulkanTexture::createTextureSampler(const gts::rendering::TextureSamplerDesc& samplerDesc)
{
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(backendContext.physicalDevice(), &properties);

    const VkFilter            magFilter = vkFilter(samplerDesc.magFilter);
    const VkFilter            minFilter = vkFilter(samplerDesc.minFilter);
    const VkSamplerMipmapMode  mipmapMode       = samplerDesc.mipmapMode == gts::rendering::TextureMipmapMode::Linear
                                                      ? VK_SAMPLER_MIPMAP_MODE_LINEAR
                                                      : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    const VkSamplerAddressMode addressU         = vkAddressMode(samplerDesc.addressU);
    const VkSamplerAddressMode addressV         = vkAddressMode(samplerDesc.addressV);
    const VkSamplerAddressMode addressW         = vkAddressMode(samplerDesc.addressW);
    const bool                 enableAnisotropy = samplerDesc.maxAnisotropy <= 0.0f || samplerDesc.maxAnisotropy > 1.0f;
    const float                requestedAnisotropy =
        samplerDesc.maxAnisotropy <= 0.0f ? properties.limits.maxSamplerAnisotropy : samplerDesc.maxAnisotropy;

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType            = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter        = magFilter;
    samplerInfo.minFilter        = minFilter;
    samplerInfo.addressModeU     = addressU;
    samplerInfo.addressModeV     = addressV;
    samplerInfo.addressModeW     = addressW;
    samplerInfo.anisotropyEnable = enableAnisotropy ? VK_TRUE : VK_FALSE;
    samplerInfo.maxAnisotropy =
        enableAnisotropy ? std::min(requestedAnisotropy, properties.limits.maxSamplerAnisotropy) : 1.0f;
    samplerInfo.borderColor             = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable           = VK_FALSE;
    samplerInfo.compareOp               = VK_COMPARE_OP_ALWAYS;
    samplerInfo.mipmapMode              = mipmapMode;
    samplerInfo.minLod                  = 0.0f;
    // Vulkan's non-mipmapped GL mapping keeps minification active while nearest mip selection rounds to level zero.
    samplerInfo.maxLod = samplerDesc.mipmapMode == gts::rendering::TextureMipmapMode::Disabled
                             ? 0.25f
                             : static_cast<float>(mipLevels - 1u);

    requireVulkanSuccess(vkCreateSampler(backendContext.device(), &samplerInfo, nullptr, &textureSampler),
                         "failed to create texture sampler");
}

void VulkanTexture::createTextureImage()
{
    VkImageCreateInfo info{};
    info.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.imageType     = VK_IMAGE_TYPE_2D;
    info.extent        = {static_cast<uint32_t>(width), static_cast<uint32_t>(height), 1};
    info.mipLevels     = mipLevels;
    info.arrayLayers   = 1;
    info.format        = textureFormat;
    info.tiling        = VK_IMAGE_TILING_OPTIMAL;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    info.usage         = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    info.samples       = VK_SAMPLE_COUNT_1_BIT;
    info.sharingMode   = VK_SHARING_MODE_EXCLUSIVE;
    requireVulkanSuccess(vkCreateImage(backendContext.device(), &info, nullptr, &textureImage),
                         "failed to create texture image");
    MemoryUtil::allocateImageMemory(backendContext.device(),
                                    backendContext.physicalDevice(),
                                    textureImage,
                                    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                    textureImageMemory);
}
