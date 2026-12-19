#pragma once

#include <array>
#include <vector>
#include <cstdint>
#include <vulkan/vulkan.h>
#include "GraphicsConstants.h"
#include "ObjectUBO.h"
#include "ResourceTypes.h"

class VulkanBackendContext;
class DescriptorSetManager;

// Manages a single large SSBO holding all per-object data.
// Objects are addressed by a slot index allocated via a free-list.
// Descriptor sets and GPU buffers are created once at startup and
// never scale with object count.
class ObjectSSBOManager
{
    public:
    static constexpr uint32_t MAX_OBJECTS = GraphicsConstants::MAX_RENDERABLE_OBJECTS;

    ObjectSSBOManager(VulkanBackendContext& backendContext, DescriptorSetManager& descriptorSetManager);

    ~ObjectSSBOManager();
    ObjectSSBOManager(const ObjectSSBOManager&)            = delete;
    ObjectSSBOManager& operator=(const ObjectSSBOManager&) = delete;

    // Returns a free slot index for a new object.
    ssbo_id_type requestSlot();

    // Returns a slot to the free-list for future reuse.
    void releaseSlot(ssbo_id_type slot);

    // Writes one object's data into the given frame's SSBO at the given slot.
    bool writeSlot(uint32_t frameIndex, ssbo_id_type slot, const ObjectUBO& data);

    uint32_t writeSlotAllFrames(ssbo_id_type slot, const ObjectUBO& data);

    uint32_t writeSlotForFrameAndMarkStale(uint32_t frameIndex, ssbo_id_type slot, const ObjectUBO& data);

    uint32_t writeSlotObjectDataForFrameAndMarkStale(uint32_t         frameIndex,
                                                     ssbo_id_type     slot,
                                                     const glm::mat4& model,
                                                     const glm::vec4& uvTransform);

    uint32_t writeSlotObjectDataAllFrames(ssbo_id_type slot, const glm::mat4& model, const glm::vec4& uvTransform);

    uint32_t writePendingSlotsForFrame(uint32_t frameIndex);

    void flushFrame(uint32_t frameIndex);

    void flushAllFrames();

    // Returns the descriptor set for the given frame index (bound to set 1).
    VkDescriptorSet getDescriptorSet(uint32_t frameIndex) const;

    private:
    VulkanBackendContext& backendContext;

    void releaseBuffers();
    void flushSlotRange(uint32_t frameIndex, ssbo_id_type firstSlot, ssbo_id_type lastSlot);

    std::vector<VkBuffer>                                                          ssboBuffers;
    std::vector<VkDeviceMemory>                                                    ssboMemory;
    std::vector<void*>                                                             ssboMapped;
    std::vector<VkDescriptorSet>                                                   descriptorSets;
    std::vector<ObjectUBO>                                                         latestObjectData;
    std::array<std::vector<ObjectUBO>, GraphicsConstants::MAX_FRAMES_IN_FLIGHT>    lastWrittenObject;
    std::array<std::vector<ssbo_id_type>, GraphicsConstants::MAX_FRAMES_IN_FLIGHT> pendingSlots;
    std::array<std::vector<uint8_t>, GraphicsConstants::MAX_FRAMES_IN_FLIGHT>      pendingSlotQueued;
    VkDeviceSize nonCoherentAtomSize = sizeof(ObjectUBO);

    // Dirty-range tracking — initialised to "empty" (min > max).
    // Updated by writeSlot; consumed and reset by flushFrame.
    std::array<uint32_t, GraphicsConstants::MAX_FRAMES_IN_FLIGHT> dirtyMin;
    std::array<uint32_t, GraphicsConstants::MAX_FRAMES_IN_FLIGHT> dirtyMax;

    std::vector<ssbo_id_type> freeList;
    ssbo_id_type              nextSlot = 0;

    static ObjectUBO emptyObjectData();

    static bool sameObjectData(const ObjectUBO& lhs, const ObjectUBO& rhs);
};
