#include "MeshResource.h"

void MeshResource::bindVertexAndIndexBuffers(VkCommandBuffer cmd) const
{
    constexpr VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(cmd, 0, 1, &vertexBuffer, &offset);
    vkCmdBindIndexBuffer(cmd, indexBuffer, 0, VK_INDEX_TYPE_UINT32);
}
