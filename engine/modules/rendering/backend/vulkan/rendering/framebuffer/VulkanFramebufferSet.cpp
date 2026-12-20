#include "VulkanFramebufferSet.h"
#include "VulkanFramebufferSetConfig.h"
#include "VulkanBackendContext.h"
#include "VulkanResult.h"
#include <stdexcept>
VulkanFramebufferSet::VulkanFramebufferSet(VulkanBackendContext&             backendContext,
                                           const VulkanFramebufferSetConfig& config)
    : backendContext(backendContext)
{
    if (backendContext.device() == VK_NULL_HANDLE)
        throw std::runtime_error("VulkanFramebufferSet: invalid VkDevice in config.");
    if (config.renderPass == VK_NULL_HANDLE)
        throw std::runtime_error("VulkanFramebufferSet: invalid VkRenderPass in config.");
    if (config.attachmentsPerFramebuffer.empty())
        throw std::runtime_error("VulkanFramebufferSet: no attachments provided.");

    try
    {
        framebuffers.resize(config.attachmentsPerFramebuffer.size());

        for (size_t i = 0; i < config.attachmentsPerFramebuffer.size(); ++i)
        {
            const auto& attachments = config.attachmentsPerFramebuffer[i];

            if (attachments.empty())
            {
                throw std::runtime_error("VulkanFramebufferSet: framebuffer has no attachments.");
            }

            VkFramebufferCreateInfo framebufferInfo{};
            framebufferInfo.sType           = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            framebufferInfo.renderPass      = config.renderPass;
            framebufferInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
            framebufferInfo.pAttachments    = attachments.data();
            framebufferInfo.width           = config.width;
            framebufferInfo.height          = config.height;
            framebufferInfo.layers          = config.layers;

            requireVulkanSuccess(
                vkCreateFramebuffer(backendContext.device(), &framebufferInfo, nullptr, &framebuffers[i]),
                "Create framebuffer");
        }
    }
    catch (...)
    {
        releaseFramebuffers();
        throw;
    }
}
VulkanFramebufferSet::~VulkanFramebufferSet()
{
    releaseFramebuffers();
}
void VulkanFramebufferSet::releaseFramebuffers()
{
    for (const auto framebuffer : framebuffers)
        vkDestroyFramebuffer(backendContext.device(), framebuffer, nullptr);
}
const std::vector<VkFramebuffer>& VulkanFramebufferSet::getFramebuffers() const
{
    return framebuffers;
}
