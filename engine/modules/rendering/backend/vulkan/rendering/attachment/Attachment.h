#pragma once

#include <vulkan/vulkan.h>

class VulkanBackendContext;
struct AttachmentConfig;

// a more general class to handle images
class Attachment
{
    public:
    Attachment(VulkanBackendContext& backendContext, const AttachmentConfig& config);
    ~Attachment();
    Attachment(const Attachment&)            = delete;
    Attachment& operator=(const Attachment&) = delete;

    VkImage     getImage() const;
    VkImageView getImageView() const;
    VkExtent2D  extent() const;

    private:
    void releaseResources();

    VulkanBackendContext& backendContext;
    VkExtent2D            imageExtent;
    VkImage               image  = VK_NULL_HANDLE;
    VkDeviceMemory        memory = VK_NULL_HANDLE;
    VkImageView           view   = VK_NULL_HANDLE;
};
