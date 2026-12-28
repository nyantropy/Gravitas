#include "ProceduralMeshPool.h"

#include <algorithm>
#include <bit>
#include <limits>
#include <stdexcept>

#include "BufferUtil.h"
#include "VulkanBackendContext.h"

ProceduralMeshPool::Page::Page(VulkanBackendContext& context, VkDeviceSize capacity)
    : device(context.device()), capacity(capacity)
{
    // One size class per page keeps every vertex and index offset aligned and reusable.
    constexpr VkDeviceSize pageBytes = 64 * 1024;
    slotCount                        = std::max<VkDeviceSize>(1, pageBytes / capacity);
    available.reserve(slotCount);
    for (size_t i = slotCount; i > 0; --i)
        available.push_back((i - 1) * capacity);
    // The scene and shadow passes repeatedly read these pages between CPU updates.
    BufferUtil::createMappedBuffer(device,
                                   context.physicalDevice(),
                                   slotCount * capacity,
                                   VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                                   buffer,
                                   memory,
                                   mapped,
                                   VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
}

ProceduralMeshPool::Page::~Page()
{
    vkUnmapMemory(device, memory);
    vkDestroyBuffer(device, buffer, nullptr);
    vkFreeMemory(device, memory, nullptr);
}

ProceduralMeshPool::ProceduralMeshPool(VulkanBackendContext& context) : context(context) {}

MeshBufferRange ProceduralMeshPool::allocate(VkDeviceSize bytes)
{
    if (bytes > std::bit_floor(std::numeric_limits<VkDeviceSize>::max()))
        throw std::invalid_argument("Invalid procedural mesh buffer size");
    const auto capacity   = std::bit_ceil(std::max<VkDeviceSize>(bytes, 256));
    auto&      candidates = nonFullPages[capacity];
    if (candidates.empty())
    {
        auto       page   = std::make_unique<Page>(context, capacity);
        const auto handle = page->buffer;
        buffers.emplace(handle, std::move(page));
        candidates.push_back(handle);
    }

    auto&      page   = *buffers.at(candidates.back());
    const auto offset = page.available.back();
    page.available.pop_back();
    if (page.available.empty())
        candidates.pop_back();
    return {page.buffer, offset, capacity, static_cast<std::byte*>(page.mapped) + offset};
}

void ProceduralMeshPool::retire(MeshBufferRange& slice)
{
    if (slice.buffer)
    {
        retired[currentFrame].push_back(slice);
        slice = {};
    }
}

void ProceduralMeshPool::beginFrame(uint32_t frame)
{
    // The slot's fence covers its submission and all earlier reads on the graphics queue.
    currentFrame    = frame;
    auto& completed = retired.at(frame);
    for (const auto& slice : completed)
    {
        auto& page       = *buffers.at(slice.buffer);
        auto& candidates = nonFullPages.at(page.capacity);
        if (page.available.empty())
            candidates.push_back(page.buffer);
        page.available.push_back(slice.offset);
        if (page.available.size() == page.slotCount)
        {
            std::erase(candidates, page.buffer);
            buffers.erase(slice.buffer);
        }
    }
    completed.clear();
}
