#pragma once
#include "GtsRealizedGeometry.h"

#include <memory>
#include <string>
#include <vector>
#include <vulkan/vulkan.h>
#include "IResourceProvider.h"
#include "LightingFrameData.h"
#include "MaterialTypes.h"

class VulkanBackendContext;
class DescriptorSetManager;
// The borrowed backend/pool and submitted GPU uses must outlive these owned resources.
class MeshManager;
class CameraBufferManager;
class TextureManager;
class FontManager;
class ObjectSSBOManager;
struct MeshResource;
struct TextureResource;
struct CameraBufferResource;
struct ObjectUBO;
namespace gts::vulkan
{
    class EnvironmentResourceManager;
}

class RenderResourceManager : public IResourceProvider
{
    private:
    std::unique_ptr<DescriptorSetManager>                    descriptorSetManager;
    std::unique_ptr<MeshManager>                             meshManager;
    std::unique_ptr<CameraBufferManager>                     cameraBufferManager;
    std::unique_ptr<TextureManager>                          textureManager;
    std::unique_ptr<gts::vulkan::EnvironmentResourceManager> environmentResourceManager;
    std::unique_ptr<FontManager>                             fontManager;
    std::unique_ptr<ObjectSSBOManager>                       objectSSBOManager;

    public:
    explicit RenderResourceManager(VulkanBackendContext& backendContext);

    ~RenderResourceManager();

    DescriptorSetManager& getDescriptorSetManager();

    mesh_id_type realizeStaticGeometry(std::shared_ptr<const GtsRealizedGeometry> geometry);

    // --- Mesh ---
    mesh_id_type requestMesh(const std::string& path) override;

    const std::vector<gts::rendering::SubmeshAssetData>* getMeshSubmeshes(mesh_id_type id) override;

    mesh_id_type getSharedQuadMesh(float w, float h) override;

    const MeshResource* getMesh(mesh_id_type id) const;

    mesh_id_type uploadProceduralMesh(mesh_id_type                        existingId,
                                      const std::vector<GtsStaticVertex>& vertices,
                                      const std::vector<uint32_t>&        indices,
                                      VertexAttributeFlags sourceAttributes = UnlitVertexAttributes) override;

    void releaseProceduralMesh(mesh_id_type id) override;

    void beginProceduralMeshUpdateBatch(uint32_t meshCount) override;

    void endProceduralMeshUpdateBatch() override;

    ProceduralMeshUploadMetrics takeProceduralMeshUploadMetrics() override;

    // --- Texture ---
    texture_id_type requestTexture(const std::string& path) override;

    texture_id_type requestTexture(const std::string& path, TextureColorSpace colorSpace) override;

    texture_id_type requestMemoryTexture(std::shared_ptr<const GtsDecodedImage> image,
                                         TextureColorSpace                      colorSpace) override;

    texture_id_type requestMaterialFallbackTexture(MaterialTextureRole role) override;

    texture_id_type requestClampedTexture(const std::string& path) override;

    texture_id_type requestPixelTexture(const std::string& path) override;

    texture_id_type requestPixelTexture(const std::string& path, TextureColorSpace colorSpace) override;

    TextureDimensions getTextureDimensions(texture_id_type id) const override;

    const TextureResource* getTexture(texture_id_type id) const;

    const std::vector<VkDescriptorSet>* getMaterialTextureDescriptorSets(const MaterialTextureIds& textures);

    const std::vector<VkDescriptorSet>*
    getEnvironmentTextureDescriptorSets(const gts::rendering::EnvironmentFrameData& environment);

    texture_id_type registerSampledImageTexture(const std::string& key,
                                                VkImageView        imageView,
                                                VkSampler          sampler,
                                                VkImageLayout      imageLayout,
                                                int                width,
                                                int                height);

    void unregisterTexture(texture_id_type id);

    // --- Font ---
    font_id_type requestFont(const std::string& path) override;

    const BitmapFont* getFont(font_id_type id) const override;

    // --- Camera / render-view buffer management ---
    view_id_type requestCameraBuffer() override;

    void releaseCameraBuffer(view_id_type id) override;

    // Writes view/proj to every frames-in-flight UBO slot for this view.
    // Called by CameraBindingSystem.
    void uploadCameraView(view_id_type id, const glm::mat4& view, const glm::mat4& proj) override;

    void uploadCameraViewFrame(uint32_t                                 frameIndex,
                               view_id_type                             id,
                               const glm::mat4&                         view,
                               const glm::mat4&                         proj,
                               const glm::vec3&                         cameraWorldPosition,
                               const gts::rendering::LightingFrameData& lighting);

    // Backend-only: returns raw GPU resource for descriptor-set binding.
    // Called only from ForwardRenderer (backend), which holds RenderResourceManager*.
    const CameraBufferResource* getCameraView(view_id_type id) const;

    // --- Object SSBO slot management ---
    ssbo_id_type requestObjectSlot() override;

    void releaseObjectSlot(ssbo_id_type slot) override;

    bool writeObjectSlot(uint32_t frameIndex, ssbo_id_type slot, const ObjectUBO& data);

    uint32_t writeObjectSlotAllFrames(ssbo_id_type slot, const ObjectUBO& data);

    uint32_t writeObjectDataAllFrames(ssbo_id_type slot, const glm::mat4& model, const glm::vec4& uvTransform);

    uint32_t writeObjectDataForFrameAndMarkStale(uint32_t         frameIndex,
                                                 ssbo_id_type     slot,
                                                 const glm::mat4& model,
                                                 const glm::vec4& uvTransform);

    uint32_t writePendingObjectDataForFrame(uint32_t frameIndex);

    void flushObjectSSBO(uint32_t frameIndex);

    void flushAllObjectSSBO();

    VkDescriptorSet getObjectSSBODescriptorSet(uint32_t frameIndex);
};
