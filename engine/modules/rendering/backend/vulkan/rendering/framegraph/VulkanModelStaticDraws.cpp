#include "VulkanModelStaticDraws.h"
#include <algorithm>
#include <array>
#include <map>
#include <stdexcept>

#include "GtsRealizedGeometry.h"
#include "GtsModelFrameData.h"
#include "RenderCommand.h"
#include "RenderResourceManager.h"
#include "VulkanModelFrame.h"

struct VulkanModelStaticDraws::Placement
{
    std::weak_ptr<const void> owner;
    RenderResourceManager*    resources = nullptr;
    ssbo_id_type              slot      = 0;
    bool                      allocated = false;
    ~Placement();
};

void VulkanModelStaticDraws::append(const GtsModelFrameData& frame, uint32_t frameIndex, VulkanModelFrame& output)
{
    auto&                                   commands = output.commands;
    std::vector<std::shared_ptr<Placement>> next;
    next.reserve(frame.staticDraws.size());
    for (const auto& draw : frame.staticDraws)
    {
        if (!draw.geometry || draw.geometry->profile() != GtsGeometryProfile::Static || !draw.occurrenceOwner ||
            draw.primitiveIndex >= draw.geometry->primitives().size())
            throw std::runtime_error("Static render resource: invalid extracted geometry/placement");
        auto& placement = placements[{draw.occurrenceOwner.get(), draw.occurrenceIndex}];
        if (placement && placement->owner.lock() != draw.occurrenceOwner)
            placement.reset();
        if (!placement)
        {
            auto created       = std::make_shared<Placement>();
            created->resources = &resources;
            created->owner     = draw.occurrenceOwner;
            created->slot      = resources.requestObjectSlot();
            created->allocated = true;
            placement          = std::move(created);
        }
        resources.writeModelObject(frameIndex, placement->slot, draw);
        const auto&   range = draw.geometry->primitives()[draw.primitiveIndex];
        RenderCommand command;
        command.meshID         = resources.realizeStaticGeometry(draw.geometry);
        command.firstIndex     = range.firstIndex;
        command.indexCount     = range.indexCount;
        command.objectSSBOSlot = placement->slot;
        next.push_back(placement);
        if (draw.shadowFaces)
        {
            if (draw.morphWeights)
                output.deformingFaces |= draw.shadowFaces;
            for (size_t slot = 0; slot < output.rigid.size(); ++slot)
            {
                const auto faces =
                    (draw.shadowFaces >> (slot * gts::rendering::ShadowFaceCount)) & gts::rendering::ShadowFaceMask;
                if (faces)
                    output.rigid[slot].push_back({command.meshID,
                                                  placement->slot,
                                                  range.firstIndex,
                                                  range.indexCount,
                                                  faces,
                                                  draw.worldFromGeometry});
            }
        }
        if (!draw.cameraVisible)
            continue;
        command.cameraViewID = frame.cameraViewID;
        command.material     = draw.material.instance;
        command.materialGpu  = draw.material.gpuHandle;
        command.variantKey   = draw.material.variantKey;
        command.renderQueue  = draw.material.renderQueue;
        command.cameraDepth  = draw.cameraDepth;
        command.colorSource  = draw.colorSource;
        commands.push_back(command);
        output.materials.upsert(draw.material);
    }
    frames.at(frameIndex).swap(next);
    std::erase_if(placements,
                  [](const auto& entry)
                  {
                      return !entry.second || entry.second->owner.expired();
                  });
    if (frame.staticDraws.empty())
        return;

    const auto drawOrder = [](const auto& a, const auto& b)
    {
        const bool aTransparent = a.renderQueue == RenderQueue::Transparent;
        const bool bTransparent = b.renderQueue == RenderQueue::Transparent;
        if (aTransparent != bTransparent)
            return !aTransparent;
        if (aTransparent && a.cameraDepth != b.cameraDepth)
            return a.cameraDepth > b.cameraDepth;
        return a.sortKey < b.sortKey;
    };
    // Scene commands usually arrive sorted. Preserve their order for equal keys when merging model draws.
    const auto tail = std::is_sorted_until(commands.begin(), commands.end(), drawOrder);
    if (tail == commands.end())
        return;
    std::stable_sort(tail, commands.end(), drawOrder);
    std::inplace_merge(commands.begin(), tail, commands.end(), drawOrder);
}

VulkanModelStaticDraws::Placement::~Placement()
{
    if (allocated)
        resources->releaseObjectSlot(slot);
}

VulkanModelStaticDraws::VulkanModelStaticDraws(RenderResourceManager& resources) : resources(resources) {}
