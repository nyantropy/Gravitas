#include "BufferUtil.h"

#include <cstring>
#include <stdexcept>
#include <utility>

#include "GtsStaticVertex.h"
#include "MemoryUtil.h"
#include "VulkanResult.h"

void BufferUtil::createVertexBuffer(VkDevice                         device,
                                    VkPhysicalDevice                 physicalDevice,
                                    VkCommandPool                    commandPool,
                                    VkQueue                          graphicsQueue,
                                    std::span<const GtsStaticVertex> vertices,
                                    VkBuffer&                        vertexBuffer,
                                    VkDeviceMemory&                  vertexBufferMemory)
{
    createDataBuffer(device,
                     physicalDevice,
                     commandPool,
                     graphicsQueue,
                     std::as_bytes(vertices),
                     VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                     vertexBuffer,
                     vertexBufferMemory);
}

void BufferUtil::createIndexBuffer(VkDevice                  device,
                                   VkCommandPool             commandPool,
                                   VkQueue                   graphicsQueue,
                                   VkPhysicalDevice          physicalDevice,
                                   std::span<const uint32_t> indices,
                                   VkBuffer&                 indexBuffer,
                                   VkDeviceMemory&           indexBufferMemory)
{
    createDataBuffer(device,
                     physicalDevice,
                     commandPool,
                     graphicsQueue,
                     std::as_bytes(indices),
                     VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                     indexBuffer,
                     indexBufferMemory);
}

void BufferUtil::createDataBuffer(VkDevice                   device,
                                  VkPhysicalDevice           physicalDevice,
                                  VkCommandPool              commandPool,
                                  VkQueue                    graphicsQueue,
                                  std::span<const std::byte> data,
                                  VkBufferUsageFlags         usage,
                                  VkBuffer&                  buffer,
                                  VkDeviceMemory&            memory)
{
    VkBuffer       staging       = VK_NULL_HANDLE;
    VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
    void*          mapped        = nullptr;
    createMappedBuffer(
        device, physicalDevice, data.size_bytes(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, staging, stagingMemory, mapped);
    std::memcpy(mapped, data.data(), data.size_bytes());
    vkUnmapMemory(device, stagingMemory);

    VkBuffer       destination       = VK_NULL_HANDLE;
    VkDeviceMemory destinationMemory = VK_NULL_HANDLE;
    try
    {
        createBuffer(device,
                     physicalDevice,
                     data.size_bytes(),
                     VK_BUFFER_USAGE_TRANSFER_DST_BIT | usage,
                     VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                     destination,
                     destinationMemory);
        copyBuffer(device, commandPool, graphicsQueue, staging, destination, data.size_bytes());
    }
    catch (...)
    {
        vkDestroyBuffer(device, destination, nullptr);
        vkFreeMemory(device, destinationMemory, nullptr);
        vkDestroyBuffer(device, staging, nullptr);
        vkFreeMemory(device, stagingMemory, nullptr);
        throw;
    }
    vkDestroyBuffer(device, staging, nullptr);
    vkFreeMemory(device, stagingMemory, nullptr);
    buffer = destination;
    memory = destinationMemory;
}

void BufferUtil::createUniformBuffers(VkDevice                     device,
                                      VkPhysicalDevice             physicalDevice,
                                      std::vector<VkBuffer>&       uniformBuffers,
                                      std::vector<VkDeviceMemory>& uniformBuffersMemory,
                                      std::vector<void*>&          uniformBuffersMapped,
                                      uint32_t                     framesInFlight,
                                      VkDeviceSize                 size)
{
    std::vector<VkBuffer>       buffers(framesInFlight, VK_NULL_HANDLE);
    std::vector<VkDeviceMemory> memory(framesInFlight, VK_NULL_HANDLE);
    std::vector<void*>          mapped(framesInFlight, nullptr);
    try
    {
        for (uint32_t i = 0; i < framesInFlight; ++i)
            createMappedBuffer(
                device, physicalDevice, size, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, buffers[i], memory[i], mapped[i]);
    }
    catch (...)
    {
        for (uint32_t i = 0; i < framesInFlight; ++i)
        {
            if (mapped[i] != nullptr)
                vkUnmapMemory(device, memory[i]);
            vkDestroyBuffer(device, buffers[i], nullptr);
            vkFreeMemory(device, memory[i], nullptr);
        }
        throw;
    }
    uniformBuffers       = std::move(buffers);
    uniformBuffersMemory = std::move(memory);
    uniformBuffersMapped = std::move(mapped);
}

void BufferUtil::createBuffer(VkDevice              device,
                              VkPhysicalDevice      physicalDevice,
                              VkDeviceSize          size,
                              VkBufferUsageFlags    usage,
                              VkMemoryPropertyFlags properties,
                              VkBuffer&             buffer,
                              VkDeviceMemory&       bufferMemory)
{
    if (size == 0)
        throw std::invalid_argument("cannot create an empty Vulkan buffer");
    VkBufferCreateInfo info{};
    info.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    info.size        = size;
    info.usage       = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkBuffer created = VK_NULL_HANDLE;
    requireVulkanSuccess(vkCreateBuffer(device, &info, nullptr, &created), "failed to create buffer");
    VkDeviceMemory memory = VK_NULL_HANDLE;
    try
    {
        VkMemoryRequirements requirements{};
        vkGetBufferMemoryRequirements(device, created, &requirements);
        VkMemoryAllocateInfo allocation{};
        allocation.sType          = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocation.allocationSize = requirements.size;
        allocation.memoryTypeIndex =
            MemoryUtil::findMemoryType(physicalDevice, requirements.memoryTypeBits, properties);
        requireVulkanSuccess(vkAllocateMemory(device, &allocation, nullptr, &memory),
                             "failed to allocate buffer memory");
        requireVulkanSuccess(vkBindBufferMemory(device, created, memory, 0), "failed to bind buffer memory");
    }
    catch (...)
    {
        vkDestroyBuffer(device, created, nullptr);
        vkFreeMemory(device, memory, nullptr);
        throw;
    }
    buffer       = created;
    bufferMemory = memory;
}

void BufferUtil::createMappedBuffer(VkDevice           device,
                                    VkPhysicalDevice   physicalDevice,
                                    VkDeviceSize       size,
                                    VkBufferUsageFlags usage,
                                    VkBuffer&          buffer,
                                    VkDeviceMemory&    memory,
                                    void*&             mapped)
{
    VkBuffer       created   = VK_NULL_HANDLE;
    VkDeviceMemory allocated = VK_NULL_HANDLE;
    createBuffer(device,
                 physicalDevice,
                 size,
                 usage,
                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                 created,
                 allocated);
    void*          data   = nullptr;
    const VkResult result = vkMapMemory(device, allocated, 0, size, 0, &data);
    if (result != VK_SUCCESS)
    {
        vkDestroyBuffer(device, created, nullptr);
        vkFreeMemory(device, allocated, nullptr);
        requireVulkanSuccess(result, "failed to map buffer memory");
    }
    buffer = created;
    memory = allocated;
    mapped = data;
}

VkCommandBuffer BufferUtil::beginSingleTimeCommands(VkDevice device, VkCommandPool commandPool)
{
    VkCommandBufferAllocateInfo allocation{};
    allocation.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocation.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocation.commandPool        = commandPool;
    allocation.commandBufferCount = 1;
    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    requireVulkanSuccess(vkAllocateCommandBuffers(device, &allocation, &commandBuffer),
                         "failed to allocate transfer commands");
    VkCommandBufferBeginInfo begin{};
    begin.sType           = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags           = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    const VkResult result = vkBeginCommandBuffer(commandBuffer, &begin);
    if (result != VK_SUCCESS)
    {
        vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
        requireVulkanSuccess(result, "failed to begin transfer commands");
    }
    return commandBuffer;
}

void BufferUtil::endSingleTimeCommands(VkDevice        device,
                                       VkQueue         graphicsQueue,
                                       VkCommandPool   commandPool,
                                       VkCommandBuffer commandBuffer)
{
    VkResult result = vkEndCommandBuffer(commandBuffer);
    if (result != VK_SUCCESS)
    {
        vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
        requireVulkanSuccess(result, "failed to end transfer commands");
    }
    VkSubmitInfo submit{};
    submit.sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers    = &commandBuffer;
    result                    = vkQueueSubmit(graphicsQueue, 1, &submit, VK_NULL_HANDLE);
    if (result != VK_SUCCESS)
    {
        vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
        requireVulkanSuccess(result, "failed to submit transfer commands");
    }
    requireVulkanSuccess(vkQueueWaitIdle(graphicsQueue), "failed to wait for transfer commands");
    vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
}

void BufferUtil::copyBuffer(VkDevice      device,
                            VkCommandPool commandPool,
                            VkQueue       graphicsQueue,
                            VkBuffer      srcBuffer,
                            VkBuffer      dstBuffer,
                            VkDeviceSize  size)
{
    const VkCommandBuffer commandBuffer = beginSingleTimeCommands(device, commandPool);
    VkBufferCopy          region{};
    region.size = size;
    vkCmdCopyBuffer(commandBuffer, srcBuffer, dstBuffer, 1, &region);
    endSingleTimeCommands(device, graphicsQueue, commandPool, commandBuffer);
}

void BufferUtil::copyBufferToImage(VkDevice      device,
                                   VkCommandPool commandPool,
                                   VkQueue       graphicsQueue,
                                   VkBuffer      buffer,
                                   VkImage       image,
                                   uint32_t      width,
                                   uint32_t      height)
{
    const VkCommandBuffer commandBuffer = beginSingleTimeCommands(device, commandPool);
    VkBufferImageCopy     region{};
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.layerCount = 1;
    region.imageExtent                 = {width, height, 1};
    vkCmdCopyBufferToImage(commandBuffer, buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    endSingleTimeCommands(device, graphicsQueue, commandPool, commandBuffer);
}

void BufferUtil::copyImageToBuffer(VkDevice      device,
                                   VkCommandPool commandPool,
                                   VkQueue       graphicsQueue,
                                   VkImage       image,
                                   VkBuffer      buffer,
                                   uint32_t      width,
                                   uint32_t      height)
{
    const VkCommandBuffer commandBuffer = beginSingleTimeCommands(device, commandPool);
    VkBufferImageCopy     region{};
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.layerCount = 1;
    region.imageExtent                 = {width, height, 1};
    vkCmdCopyImageToBuffer(commandBuffer, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer, 1, &region);
    endSingleTimeCommands(device, graphicsQueue, commandPool, commandBuffer);
}
