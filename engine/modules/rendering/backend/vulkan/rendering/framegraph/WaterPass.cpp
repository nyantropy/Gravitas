#include "WaterPass.h"

#include <array>

#include "Attachment.h"
#include "AttachmentConfig.h"
#include "DescriptorSetManager.h"
#include "GlmConfig.h"
#include "GraphicsConstants.h"
#include "MaterialTypes.h"
#include "RenderViewport.h"
#include "VulkanBackendContext.h"
#include "VulkanPipeline.h"
#include "VulkanPipelineConfig.h"
#include "VulkanRenderPass.h"
#include "VulkanRenderPassConfig.h"
#include "VulkanResult.h"

namespace
{
    struct WaterMaterial
    {
        glm::vec4 baseColor;
        glm::vec4 deepColorAbsorption;
        glm::vec4 flowDisplacementTurbulence;
        glm::vec2 refractionFoam;
    };
    struct WaterView
    {
        float     seconds;
        float     padding;
        glm::vec4 viewport;
    };
    constexpr VkShaderStageFlags WaterStages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
} // namespace

WaterPass::WaterPass(VulkanBackendContext& context,
                     DescriptorSetManager& descriptors,
                     const VkExtent2D      extent,
                     const VkFormat        colorFormat,
                     const VkFormat        depthFormat,
                     const VkImageLayout   colorLayout)
    : context(context), descriptors(descriptors), colorLayout(colorLayout), depthAspects(VK_IMAGE_ASPECT_DEPTH_BIT)
{
    if (depthFormat == VK_FORMAT_D32_SFLOAT_S8_UINT || depthFormat == VK_FORMAT_D24_UNORM_S8_UINT)
        depthAspects |= VK_IMAGE_ASPECT_STENCIL_BIT;

    AttachmentConfig copy;
    copy.width               = extent.width;
    copy.height              = extent.height;
    copy.tiling              = VK_IMAGE_TILING_OPTIMAL;
    copy.memoryPropertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    copy.imageUsageFlags     = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    copy.format              = colorFormat;
    copy.imageAspectFlags    = VK_IMAGE_ASPECT_COLOR_BIT;
    sceneColor               = std::make_unique<Attachment>(context, copy);
    copy.format              = depthFormat;
    copy.imageAspectFlags    = VK_IMAGE_ASPECT_DEPTH_BIT;
    sceneDepth               = std::make_unique<Attachment>(context, copy);

    VulkanRenderPassConfig pass;
    pass.colorFormat        = colorFormat;
    pass.colorLoadOp        = VK_ATTACHMENT_LOAD_OP_LOAD;
    pass.colorInitialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    pass.colorFinalLayout   = colorLayout;
    pass.depthFormat        = depthFormat;
    pass.depthLoadOp        = VK_ATTACHMENT_LOAD_OP_LOAD;
    pass.depthStoreOp       = VK_ATTACHMENT_STORE_OP_STORE;
    pass.depthInitialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    continuation            = std::make_unique<VulkanRenderPass>(context, pass);

    VulkanPipelineConfig config;
    config.vertexShaderPath   = GraphicsConstants::WATER_V_SHADER_PATH;
    config.fragmentShaderPath = GraphicsConstants::WATER_F_SHADER_PATH;
    config.vkRenderPass       = continuation->getRenderPass();
    config.pushConstantSize   = sizeof(WaterMaterial) + sizeof(WaterView);
    config.pushConstantStages = WaterStages;
    config.vertexBindings.push_back({1, sizeof(uint32_t), VK_VERTEX_INPUT_RATE_INSTANCE});
    config.vertexAttributes.push_back({5, 1, VK_FORMAT_R32_UINT, 0});
    const auto& layouts         = descriptors.getDescriptorSetLayouts();
    config.descriptorSetLayouts = {layouts[0], layouts[1], layouts[2], layouts[2]};
    surface                     = std::make_unique<VulkanPipeline>(context, descriptors, config);
    config.cullMode             = VK_CULL_MODE_NONE;
    sheet                       = std::make_unique<VulkanPipeline>(context, descriptors, config);

    VkSamplerCreateInfo info{};
    info.sType        = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    info.addressModeU = info.addressModeV = info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    requireVulkanSuccess(vkCreateSampler(context.device(), &info, nullptr, &sampler), "create water sampler");
    try
    {
        const std::array images{
            VkDescriptorImageInfo{sampler, sceneColor->getImageView(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            VkDescriptorImageInfo{sampler, sceneDepth->getImageView(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
        sceneSets = descriptors.allocateForSampledImages(images);
    }
    catch (...)
    {
        vkDestroySampler(context.device(), sampler, nullptr);
        throw;
    }
}

WaterPass::~WaterPass()
{
    descriptors.freeSampledImageSets(sceneSets);
    vkDestroySampler(context.device(), sampler, nullptr);
}

void WaterPass::begin(VkCommandBuffer           cmd,
                      VkRenderPassBeginInfo     pass,
                      const VkImage             color,
                      const VkImage             depth,
                      const RenderViewportRect& viewport) const
{
    constexpr auto                      attachmentStages = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                                           VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                                                           VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    constexpr auto                      sampled          = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    std::array<VkImageMemoryBarrier, 4> barriers{};
    for (auto& barrier : barriers)
    {
        barrier.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.subresourceRange                                  = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    }
    barriers[0].image                       = color;
    barriers[0].oldLayout                   = colorLayout;
    barriers[0].srcAccessMask               = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    barriers[1].image                       = depth;
    barriers[1].oldLayout                   = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    barriers[1].srcAccessMask               = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    barriers[2].image                       = sceneColor->getImage();
    barriers[3].image                       = sceneDepth->getImage();
    barriers[1].subresourceRange.aspectMask = barriers[3].subresourceRange.aspectMask = depthAspects;

    // Discard the previous snapshot after its fragment reads have completed.
    for (size_t i = 0; i < 2; ++i)
    {
        barriers[i].newLayout         = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        barriers[i].dstAccessMask     = VK_ACCESS_TRANSFER_READ_BIT;
        barriers[i + 2].newLayout     = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barriers[i + 2].dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    }
    vkCmdPipelineBarrier(cmd,
                         attachmentStages | sampled,
                         VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0,
                         0,
                         nullptr,
                         0,
                         nullptr,
                         barriers.size(),
                         barriers.data());

    const std::array<VkImageAspectFlags, 2> aspects{VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_ASPECT_DEPTH_BIT};
    for (size_t i = 0; i < aspects.size(); ++i)
    {
        auto&       source = barriers[i];
        auto&       copy   = barriers[i + 2];
        VkImageCopy region{};
        region.srcOffset = region.dstOffset = {viewport.x, viewport.y, 0};
        region.srcSubresource = region.dstSubresource = {aspects[i], 0, 0, 1};
        region.extent = {static_cast<uint32_t>(viewport.width), static_cast<uint32_t>(viewport.height), 1};
        vkCmdCopyImage(cmd, source.image, source.newLayout, copy.image, copy.newLayout, 1, &region);
        source.oldLayout     = source.newLayout;
        source.srcAccessMask = source.dstAccessMask;
        copy.oldLayout       = copy.newLayout;
        copy.srcAccessMask   = copy.dstAccessMask;
        copy.newLayout       = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        copy.dstAccessMask   = VK_ACCESS_SHADER_READ_BIT;
    }
    barriers[0].newLayout     = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barriers[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    barriers[1].newLayout     = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    barriers[1].dstAccessMask =
        VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    vkCmdPipelineBarrier(cmd,
                         VK_PIPELINE_STAGE_TRANSFER_BIT,
                         attachmentStages | sampled,
                         0,
                         0,
                         nullptr,
                         0,
                         nullptr,
                         barriers.size(),
                         barriers.data());

    pass.renderPass      = continuation->getRenderPass();
    pass.clearValueCount = 0;
    pass.pClearValues    = nullptr;
    vkCmdBeginRenderPass(cmd, &pass, VK_SUBPASS_CONTENTS_INLINE);
}

VulkanPipeline& WaterPass::pipeline(const bool doubleSided) const
{
    return doubleSided ? *sheet : *surface;
}

void WaterPass::bindView(VkCommandBuffer           cmd,
                         const uint32_t            frame,
                         const VkDescriptorSet     camera,
                         const VkDescriptorSet     objects,
                         const RenderViewportRect& viewport,
                         const float               seconds) const
{
    const std::array sets{camera, objects};
    const auto       layout = surface->getPipelineLayout();
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, sets.size(), sets.data(), 0, nullptr);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 3, 1, &sceneSets[frame], 0, nullptr);
    const WaterView view{seconds, 0, {viewport.x, viewport.y, viewport.width, viewport.height}};
    vkCmdPushConstants(cmd, layout, WaterStages, sizeof(WaterMaterial), sizeof(view), &view);
}

void WaterPass::bindMaterial(VkCommandBuffer cmd, const MaterialFrameState& material) const
{
    const auto&         water = material.water;
    const WaterMaterial push{material.parameters.baseColor,
                             {water.deepColor, water.absorption},
                             {water.flowVelocity, water.displacement, water.turbulence},
                             {water.refraction, water.foam}};
    vkCmdPushConstants(cmd, surface->getPipelineLayout(), WaterStages, 0, sizeof(push), &push);
}
