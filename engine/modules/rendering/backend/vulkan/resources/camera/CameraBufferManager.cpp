#include "CameraBufferManager.h"
#include <cstring>
#include <utility>
#include "BufferUtil.h"
#include "CameraBufferResource.h"
#include "CameraUBO.h"
#include "DescriptorSetManager.h"
#include "GraphicsConstants.h"
#include "LightingFrameData.h"
#include "VulkanBackendContext.h"

CameraBufferManager::CameraBufferManager(VulkanBackendContext& backendContext,
                                         DescriptorSetManager& descriptorSetManager)
    : backendContext(backendContext), descriptorSetManager(descriptorSetManager)
{
}

CameraBufferManager::~CameraBufferManager()
{
    for (auto& [id, resource] : idToView)
        releaseViewResources(*resource);
}

view_id_type CameraBufferManager::createView()
{
    auto res = std::make_unique<CameraBufferResource>();

    BufferUtil::createUniformBuffers(backendContext.device(),
                                     backendContext.physicalDevice(),
                                     res->uniformBuffers,
                                     res->uniformBuffersMemory,
                                     res->uniformBuffersMapped,
                                     GraphicsConstants::MAX_FRAMES_IN_FLIGHT,
                                     sizeof(CameraUBO));

    try
    {
        res->descriptorSets = descriptorSetManager.allocateForUniformBuffer(res->uniformBuffers, sizeof(CameraUBO));
    }
    catch (...)
    {
        releaseViewResources(*res);
        throw;
    }
    view_id_type id = nextID++;
    idToView[id]    = std::move(res);
    return id;
}

void CameraBufferManager::destroyView(view_id_type id)
{
    const auto it = idToView.find(id);
    if (it == idToView.end())
        return;
    releaseViewResources(*it->second);
    idToView.erase(it);
}

CameraBufferResource* CameraBufferManager::getView(view_id_type id)
{
    auto it = idToView.find(id);
    return (it != idToView.end()) ? it->second.get() : nullptr;
}

void CameraBufferManager::uploadView(view_id_type id, const glm::mat4& view, const glm::mat4& proj)
{
    CameraBufferResource* res = getView(id);
    if (!res)
        return;

    const CameraUBO ubo = makeCameraUbo(view, proj, {0.0f, 0.0f, 0.0f}, gts::rendering::defaultLightingFrameData());

    for (void* mapped : res->uniformBuffersMapped)
        memcpy(mapped, &ubo, sizeof(CameraUBO));
}

void CameraBufferManager::uploadViewFrame(uint32_t                                    frameIndex,
                                          view_id_type                                id,
                                          const CameraUBO&                            ubo,
                                          const gts::rendering::EnvironmentFrameData& environment)
{
    CameraBufferResource* res = getView(id);
    if (!res || frameIndex >= res->uniformBuffersMapped.size())
        return;

    memcpy(res->uniformBuffersMapped[frameIndex], &ubo, sizeof(CameraUBO));
    res->environment = environment;
}

void CameraBufferManager::releaseViewResources(CameraBufferResource& resource)
{
    // Return descriptor sets to the UBO pool before freeing the buffers.
    // The pool is created with FREE_DESCRIPTOR_SET_BIT specifically for this.
    descriptorSetManager.freeUniformBufferSets(resource.descriptorSets);
    for (size_t i = 0; i < resource.uniformBuffers.size(); ++i)
    {
        if (resource.uniformBuffersMapped[i] != nullptr)
            vkUnmapMemory(backendContext.device(), resource.uniformBuffersMemory[i]);
        vkDestroyBuffer(backendContext.device(), resource.uniformBuffers[i], nullptr);
        vkFreeMemory(backendContext.device(), resource.uniformBuffersMemory[i], nullptr);
    }
}
