#include "VulkanRenderPass.h"
#include "VulkanRenderPassConfig.h"
#include "VulkanBackendContext.h"
#include "VulkanResult.h"
#include <vector>
VulkanRenderPass::VulkanRenderPass(VulkanBackendContext& backendContext, const VulkanRenderPassConfig& config)
    : backendContext(backendContext)
{
    VkAttachmentDescription colorAttachment{};
    colorAttachment.format         = config.colorFormat;
    colorAttachment.samples        = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp         = config.colorLoadOp;
    colorAttachment.storeOp        = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp  = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout  = config.colorInitialLayout;
    colorAttachment.finalLayout    = config.colorFinalLayout;

    VkAttachmentReference colorAttachmentRef{};
    colorAttachmentRef.attachment = 0;
    colorAttachmentRef.layout     = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint    = VK_PIPELINE_BIND_POINT_GRAPHICS;
    const bool hasColor          = config.colorFormat != VK_FORMAT_UNDEFINED;
    subpass.colorAttachmentCount = hasColor ? 1 : 0;
    subpass.pColorAttachments    = &colorAttachmentRef;

    VkSubpassDependency dependency{};
    dependency.srcSubpass    = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass    = 0;
    dependency.srcStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dependency.dstStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    // Offscreen color may still be sampled by the preceding frame during reuse.
    if (config.hasDepthAttachment || config.colorFinalLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL)
        dependency.srcStageMask |= VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    // Clear and continuation passes use the same framebuffers and compatible dependencies.
    if (config.hasDepthAttachment || config.colorLoadOp == VK_ATTACHMENT_LOAD_OP_LOAD)
        dependency.dstAccessMask |= VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;

    std::vector<VkAttachmentDescription> attachments;
    if (hasColor)
        attachments.push_back(colorAttachment);

    VkAttachmentDescription depthAttachment{};
    VkAttachmentReference   depthAttachmentRef{};

    if (config.hasDepthAttachment)
    {
        depthAttachment.format         = config.depthFormat;
        depthAttachment.samples        = VK_SAMPLE_COUNT_1_BIT;
        depthAttachment.loadOp         = config.depthLoadOp;
        depthAttachment.storeOp        = config.depthStoreOp;
        depthAttachment.stencilLoadOp  = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        depthAttachment.initialLayout  = config.depthInitialLayout;
        depthAttachment.finalLayout    = config.depthFinalLayout;

        depthAttachmentRef.attachment = static_cast<uint32_t>(attachments.size());
        depthAttachmentRef.layout     = config.depthAttachmentLayout;

        subpass.pDepthStencilAttachment = &depthAttachmentRef;

        // The next frame reuses scene attachments after the output and particle shaders sample them.
        dependency.srcStageMask |=
            VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        dependency.srcAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        dependency.dstStageMask |= VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        dependency.dstAccessMask |=
            VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        attachments.push_back(depthAttachment);
    }

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType           = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
    renderPassInfo.pAttachments    = attachments.data();
    renderPassInfo.subpassCount    = 1;
    renderPassInfo.pSubpasses      = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies   = &dependency;

    requireVulkanSuccess(vkCreateRenderPass(backendContext.device(), &renderPassInfo, nullptr, &renderPass),
                         "Create render pass");
}

VulkanRenderPass::~VulkanRenderPass()
{
    vkDestroyRenderPass(backendContext.device(), renderPass, nullptr);
}
VkRenderPass VulkanRenderPass::getRenderPass() const
{
    return renderPass;
}
