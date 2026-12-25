#include "VulkanMorphBuffers.h"

#include <algorithm>
#include <span>
#include <stdexcept>

#include "GtsModelFrameData.h"
#include "GtsRealizedGeometry.h"
#include "VulkanBackendContext.h"
#include "VulkanSkinningBuffer.h"

namespace
{
    struct Delta
    {
        glm::vec4 position;
        glm::vec4 normal;
    };
    static_assert(sizeof(Delta) == 32);
} // namespace

VulkanMorphBuffers::VulkanMorphBuffers(VulkanBackendContext& context) : context(context)
{
    static_assert(sizeof(Influence) == 8);
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(context.physicalDevice(), &properties);
    maxBytes = properties.limits.maxStorageBufferRange;
}

void VulkanMorphBuffers::prepare(uint32_t                 frame,
                                 VkDescriptorSet          objects,
                                 const GtsModelFrameData& scene,
                                 const GtsModelFrameData* preview)
{
    // Reserve room for every visible weight before any pass binds the object set.
    // Recording then appends just the active targets of each occurrence.
    influences.clear();
    size_t     count   = 0;
    bool       changed = false;
    const auto collect = [&](const auto& draws)
    {
        for (const auto& draw : draws)
        {
            if (!draw.morphWeights || draw.primitiveIndex != 0)
                continue;
            if (draw.morphWeights->size() > maxBytes / sizeof(Influence) - count)
                throw std::runtime_error("Morph weights exceed the Vulkan storage buffer range");
            count += draw.morphWeights->size();
            auto& mesh = meshes[draw.geometry.get()];
            if (mesh.geometry.expired())
            {
                mesh.geometry = draw.geometry;
                changed       = true;
            }
        }
    };
    for (const auto* view : {&scene, preview})
    {
        if (!view)
            continue;
        collect(view->staticDraws);
        collect(view->skinnedDraws);
    }
    if (count == 0)
        return;

    // Keep culled meshes resident. Each fenced frame retains the delta allocation
    // it bound, even if a newly encountered mesh changes the packed offsets.
    if (changed)
    {
        std::vector<Delta> vertices;
        for (auto entry = meshes.begin(); entry != meshes.end();)
        {
            auto&      mesh     = entry->second;
            const auto geometry = mesh.geometry.lock();
            if (!geometry)
            {
                entry = meshes.erase(entry);
                continue;
            }
            mesh.firstDelta = static_cast<uint32_t>(vertices.size());
            for (const auto& target : geometry->morphTargets())
            {
                if (target.positionDeltas.size() > maxBytes / sizeof(Delta) - vertices.size())
                    throw std::runtime_error("Morph deltas exceed the Vulkan storage buffer range");
                for (size_t i = 0; i < target.positionDeltas.size(); ++i)
                    vertices.push_back({glm::vec4(target.positionDeltas[i], 0), glm::vec4(target.normalDeltas[i], 0)});
            }
            ++entry;
        }
        deltas = std::make_shared<VulkanSkinningBuffer>(
            context, std::as_bytes(std::span(vertices)), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    }

    auto&      bound = frames.at(frame);
    const auto bytes = count * sizeof(Influence);
    if (!bound.weights || bound.weights->capacity() < bytes)
        bound.weights = std::make_unique<VulkanSkinningBuffer>(context.device(),
                                                               context.physicalDevice(),
                                                               std::min(maxBytes, 2 * static_cast<VkDeviceSize>(bytes)),
                                                               VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    else if (bound.deltas == deltas)
        return;

    const VkDescriptorBufferInfo buffers[] = {{deltas->handle(), 0, deltas->capacity()},
                                              {bound.weights->handle(), 0, bound.weights->capacity()}};
    VkWriteDescriptorSet         writes[2]{};
    for (uint32_t i = 0; i < 2; ++i)
    {
        auto& write           = writes[i];
        write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet          = objects;
        write.dstBinding      = i + 1;
        write.descriptorCount = 1;
        write.descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        write.pBufferInfo     = &buffers[i];
    }
    vkUpdateDescriptorSets(context.device(), 2, writes, 0, nullptr);
    bound.deltas = deltas;
}

glm::uvec2 VulkanMorphBuffers::append(const GtsModelDraw& draw)
{
    if (!draw.morphWeights)
        return {};
    const auto start  = influences.size();
    const auto first  = meshes.at(draw.geometry.get()).firstDelta;
    const auto stride = draw.geometry->morphTargets().front().positionDeltas.size();
    for (size_t i = 0; i < draw.morphWeights->size(); ++i)
    {
        const float weight = (*draw.morphWeights)[i];
        if (weight != 0)
            influences.push_back({static_cast<uint32_t>(first + i * stride), weight});
    }
    return {static_cast<uint32_t>(start), static_cast<uint32_t>(influences.size() - start)};
}

void VulkanMorphBuffers::uploadWeights(uint32_t frame)
{
    if (!influences.empty())
        frames.at(frame).weights->write(influences.data(), influences.size() * sizeof(Influence));
}
