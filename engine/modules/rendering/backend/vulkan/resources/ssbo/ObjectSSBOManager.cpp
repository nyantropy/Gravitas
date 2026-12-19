#include "ObjectSSBOManager.h"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <limits>
#include "BufferUtil.h"
#include "DescriptorSetManager.h"
#include "VulkanBackendContext.h"
#include "VulkanResult.h"

ObjectSSBOManager::ObjectSSBOManager(VulkanBackendContext& backendContext, DescriptorSetManager& descriptorSetManager)
    : backendContext(backendContext)
{
    VkDeviceSize               bufferSize = static_cast<VkDeviceSize>(MAX_OBJECTS) * sizeof(ObjectUBO);
    uint32_t                   frames     = static_cast<uint32_t>(GraphicsConstants::MAX_FRAMES_IN_FLIGHT);
    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(backendContext.physicalDevice(), &props);
    nonCoherentAtomSize = props.limits.nonCoherentAtomSize;

    ssboBuffers.resize(frames);
    ssboMemory.resize(frames);
    ssboMapped.resize(frames);

    try
    {
        for (uint32_t i = 0; i < frames; ++i)
        {
            BufferUtil::createBuffer(backendContext.device(),
                                     backendContext.physicalDevice(),
                                     bufferSize,
                                     VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
                                     ssboBuffers[i],
                                     ssboMemory[i]);

            requireVulkanSuccess(vkMapMemory(backendContext.device(), ssboMemory[i], 0, bufferSize, 0, &ssboMapped[i]),
                                 "failed to map object storage buffer");

            // zero-initialize so unwritten slots don't contain garbage
            std::memset(ssboMapped[i], 0, static_cast<size_t>(bufferSize));
            lastWrittenObject[i].resize(MAX_OBJECTS, emptyObjectData());
            pendingSlotQueued[i].resize(MAX_OBJECTS, 0u);
        }
        latestObjectData.resize(MAX_OBJECTS, emptyObjectData());

        descriptorSets = descriptorSetManager.allocateForObjectSSBO(ssboBuffers, bufferSize);

        for (uint32_t i = 0; i < GraphicsConstants::MAX_FRAMES_IN_FLIGHT; ++i)
        {
            dirtyMin[i] = std::numeric_limits<uint32_t>::max();
            dirtyMax[i] = 0;
        }
    }
    catch (...)
    {
        releaseBuffers();
        throw;
    }
}

ObjectSSBOManager::~ObjectSSBOManager()
{
    releaseBuffers();
}

ssbo_id_type ObjectSSBOManager::requestSlot()
{
    if (!freeList.empty())
    {
        ssbo_id_type slot = freeList.back();
        freeList.pop_back();
        return slot;
    }

    assert(nextSlot < MAX_OBJECTS && "ObjectSSBOManager: MAX_OBJECTS exceeded");
    return nextSlot++;
}

void ObjectSSBOManager::releaseSlot(ssbo_id_type slot)
{
    ObjectUBO empty = emptyObjectData();
    for (uint32_t f = 0; f < static_cast<uint32_t>(ssboMapped.size()); ++f)
    {
        ObjectUBO* base = reinterpret_cast<ObjectUBO*>(ssboMapped[f]);
        base[slot]      = empty;
        flushSlotRange(f, slot, slot);
    }

    freeList.push_back(slot);
    for (auto& frameCache : lastWrittenObject)
        frameCache[slot] = emptyObjectData();
    latestObjectData[slot] = empty;
    for (auto& frameFlags : pendingSlotQueued)
        frameFlags[slot] = 0u;
}

bool ObjectSSBOManager::writeSlot(uint32_t frameIndex, ssbo_id_type slot, const ObjectUBO& data)
{
    if (sameObjectData(lastWrittenObject[frameIndex][slot], data))
        return false;

    lastWrittenObject[frameIndex][slot] = data;
    ObjectUBO* base                     = reinterpret_cast<ObjectUBO*>(ssboMapped[frameIndex]);
    base[slot]                          = data;

    const uint32_t slotU32 = static_cast<uint32_t>(slot);
    dirtyMin[frameIndex]   = std::min(dirtyMin[frameIndex], slotU32);
    dirtyMax[frameIndex]   = std::max(dirtyMax[frameIndex], slotU32);

    return true;
}

uint32_t ObjectSSBOManager::writeSlotAllFrames(ssbo_id_type slot, const ObjectUBO& data)
{
    uint32_t writes        = 0;
    latestObjectData[slot] = data;
    for (uint32_t frameIndex = 0; frameIndex < static_cast<uint32_t>(ssboMapped.size()); ++frameIndex)
    {
        pendingSlotQueued[frameIndex][slot] = 0u;
        if (writeSlot(frameIndex, slot, data))
            writes += 1;
    }

    return writes;
}

uint32_t ObjectSSBOManager::writeSlotForFrameAndMarkStale(uint32_t frameIndex, ssbo_id_type slot, const ObjectUBO& data)
{
    const bool latestChanged = !sameObjectData(latestObjectData[slot], data);
    if (latestChanged)
    {
        latestObjectData[slot] = data;
        for (uint32_t otherFrame = 0; otherFrame < static_cast<uint32_t>(ssboMapped.size()); ++otherFrame)
        {
            if (otherFrame != frameIndex)
            {
                if (pendingSlotQueued[otherFrame][slot] == 0u)
                {
                    pendingSlotQueued[otherFrame][slot] = 1u;
                    pendingSlots[otherFrame].push_back(slot);
                }
            }
        }
    }

    const bool wrote                    = writeSlot(frameIndex, slot, data);
    pendingSlotQueued[frameIndex][slot] = 0u;
    return wrote ? 1u : 0u;
}

uint32_t ObjectSSBOManager::writeSlotObjectDataForFrameAndMarkStale(uint32_t         frameIndex,
                                                                    ssbo_id_type     slot,
                                                                    const glm::mat4& model,
                                                                    const glm::vec4& uvTransform)
{
    ObjectUBO data   = latestObjectData[slot];
    data.model       = model;
    data.uvTransform = uvTransform;
    return writeSlotForFrameAndMarkStale(frameIndex, slot, data);
}

uint32_t
ObjectSSBOManager::writeSlotObjectDataAllFrames(ssbo_id_type slot, const glm::mat4& model, const glm::vec4& uvTransform)
{
    ObjectUBO data   = latestObjectData[slot];
    data.model       = model;
    data.uvTransform = uvTransform;
    return writeSlotAllFrames(slot, data);
}

uint32_t ObjectSSBOManager::writePendingSlotsForFrame(uint32_t frameIndex)
{
    uint32_t                   writes = 0;
    std::vector<ssbo_id_type>& slots  = pendingSlots[frameIndex];
    for (ssbo_id_type slot : slots)
    {
        if (pendingSlotQueued[frameIndex][slot] == 0u)
            continue;

        pendingSlotQueued[frameIndex][slot] = 0u;
        if (writeSlot(frameIndex, slot, latestObjectData[slot]))
            writes += 1;
    }
    slots.clear();
    return writes;
}

void ObjectSSBOManager::flushFrame(uint32_t frameIndex)
{
    // Dirty-range tracking: part of the engine's dirty-notification pattern.
    // Only the modified slot range is flushed to GPU each frame.
    // See also: sortOrderDirty in RenderCommandExtractor (sort path).
    if (dirtyMin[frameIndex] > dirtyMax[frameIndex])
        return;

    flushSlotRange(frameIndex, dirtyMin[frameIndex], dirtyMax[frameIndex]);

    dirtyMin[frameIndex] = std::numeric_limits<uint32_t>::max();
    dirtyMax[frameIndex] = 0;
}

void ObjectSSBOManager::flushAllFrames()
{
    for (uint32_t frameIndex = 0; frameIndex < static_cast<uint32_t>(ssboMemory.size()); ++frameIndex)
        flushFrame(frameIndex);
}

VkDescriptorSet ObjectSSBOManager::getDescriptorSet(uint32_t frameIndex) const
{
    return descriptorSets[frameIndex];
}

void ObjectSSBOManager::flushSlotRange(uint32_t frameIndex, ssbo_id_type firstSlot, ssbo_id_type lastSlot)
{
    const VkDeviceSize  slotSize      = sizeof(ObjectUBO);
    const VkDeviceSize  totalSize     = static_cast<VkDeviceSize>(MAX_OBJECTS) * slotSize;
    const VkDeviceSize  atomSize      = nonCoherentAtomSize > 0 ? nonCoherentAtomSize : slotSize;
    const VkDeviceSize  rawOffset     = static_cast<VkDeviceSize>(firstSlot) * slotSize;
    const VkDeviceSize  rawEnd        = (static_cast<VkDeviceSize>(lastSlot) + 1) * slotSize;
    const VkDeviceSize  alignedOffset = (rawOffset / atomSize) * atomSize;
    const VkDeviceSize  alignedEnd    = std::min(((rawEnd + atomSize - 1) / atomSize) * atomSize, totalSize);
    VkMappedMemoryRange range{};
    range.sType  = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
    range.memory = ssboMemory[frameIndex];
    range.offset = alignedOffset;
    range.size   = alignedEnd - alignedOffset;
    requireVulkanSuccess(vkFlushMappedMemoryRanges(backendContext.device(), 1, &range),
                         "failed to flush object storage buffer");
}

ObjectUBO ObjectSSBOManager::emptyObjectData()
{
    ObjectUBO empty{};
    empty.model       = glm::mat4(0.0f);
    empty.uvTransform = {1.0f, 1.0f, 0.0f, 0.0f};
    return empty;
}

bool ObjectSSBOManager::sameObjectData(const ObjectUBO& lhs, const ObjectUBO& rhs)
{
    return lhs.model == rhs.model && lhs.uvTransform == rhs.uvTransform;
}

void ObjectSSBOManager::releaseBuffers()
{
    for (size_t i = 0; i < ssboBuffers.size(); ++i)
    {
        if (ssboMapped[i])
            vkUnmapMemory(backendContext.device(), ssboMemory[i]);
        if (ssboBuffers[i] != VK_NULL_HANDLE)
            vkDestroyBuffer(backendContext.device(), ssboBuffers[i], nullptr);
        if (ssboMemory[i] != VK_NULL_HANDLE)
            vkFreeMemory(backendContext.device(), ssboMemory[i], nullptr);
    }
}
