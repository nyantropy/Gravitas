#pragma once

#include <memory>
#include <unordered_map>
#include "GlmConfig.h"
#include "ResourceTypes.h"

class VulkanBackendContext;
class DescriptorSetManager;
struct CameraBufferResource;
struct CameraUBO;
namespace gts::rendering
{
    struct LightingFrameData;
}

// Manages camera (view) UBOs exclusively.
//
// One render view = one CameraBufferResource containing:
//   - framesInFlight UBOs, persistently mapped
//   - framesInFlight descriptor sets (set 0, camera UBO layout)
//
// The manager is intentionally unaware of per-object data; that lives in
// ObjectSSBOManager.  A scene with multiple cameras creates multiple views
// and binds the appropriate one during recording.
// The borrowed backend/pool and submitted GPU uses must outlive these owned resources.
class CameraBufferManager
{
    public:
    CameraBufferManager(VulkanBackendContext& backendContext, DescriptorSetManager& descriptorSetManager);

    ~CameraBufferManager();

    // Allocates UBOs and a descriptor set for a new render view.
    // Returns a stable view_id_type handle; 0 is reserved as invalid.
    view_id_type createView();

    // Frees the GPU resources for the given view.
    void destroyView(view_id_type id);

    // Returns the GPU resource for the given view, or nullptr if invalid.
    CameraBufferResource* getView(view_id_type id);

    // Writes view/proj matrices to every UBO slot for this render view.
    void uploadView(view_id_type id, const glm::mat4& view, const glm::mat4& proj);

    // Writes view/proj matrices only to the frame slot whose fence has
    // already been waited by the renderer.
    void uploadViewFrame(uint32_t                                 frameIndex,
                         view_id_type                             id,
                         const glm::mat4&                         view,
                         const glm::mat4&                         proj,
                         const glm::vec3&                         cameraWorldPosition,
                         const gts::rendering::LightingFrameData& lighting);

    private:
    void             releaseViewResources(CameraBufferResource& resource);
    static CameraUBO makeCameraUbo(const glm::mat4&                         view,
                                   const glm::mat4&                         proj,
                                   const glm::vec3&                         cameraWorldPosition,
                                   const gts::rendering::LightingFrameData& lighting);

    VulkanBackendContext&                                                   backendContext;
    DescriptorSetManager&                                                   descriptorSetManager;
    std::unordered_map<view_id_type, std::unique_ptr<CameraBufferResource>> idToView;
    view_id_type                                                            nextID = 1; // 0 = invalid
};
