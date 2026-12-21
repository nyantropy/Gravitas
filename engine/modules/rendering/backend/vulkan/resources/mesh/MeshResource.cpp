#include "MeshResource.h"

void MeshResource::bindVertexAndIndexBuffers(VkCommandBuffer cmd) const
{
    vkCmdBindVertexBuffers(cmd, 0, 1, &vertexRange.buffer, &vertexRange.offset);
    vkCmdBindIndexBuffer(cmd, indexRange.buffer, indexRange.offset, VK_INDEX_TYPE_UINT32);
}
