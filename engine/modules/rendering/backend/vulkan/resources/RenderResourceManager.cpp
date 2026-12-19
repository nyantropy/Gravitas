#include "RenderResourceManager.h"
#include <utility>
#include "CameraBufferManager.h"
#include "CameraBufferResource.h"
#include "DescriptorSetManager.h"
#include "EnvironmentResourceManager.h"
#include "FontManager.h"
#include "GraphicsConstants.h"
#include "MeshManager.h"
#include "MeshResource.h"
#include "ObjectSSBOManager.h"
#include "TextureManager.h"

RenderResourceManager::RenderResourceManager(VulkanBackendContext& backendContext)
{
    descriptorSetManager =
        std::make_unique<DescriptorSetManager>(backendContext, GraphicsConstants::MAX_FRAMES_IN_FLIGHT);

    meshManager         = std::make_unique<MeshManager>(backendContext);
    cameraBufferManager = std::make_unique<CameraBufferManager>(backendContext, *descriptorSetManager);
    textureManager      = std::make_unique<TextureManager>(backendContext, *descriptorSetManager);
    environmentResourceManager =
        std::make_unique<gts::vulkan::EnvironmentResourceManager>(backendContext, *descriptorSetManager);
    fontManager = std::make_unique<FontManager>(*textureManager);

    objectSSBOManager = std::make_unique<ObjectSSBOManager>(backendContext, *descriptorSetManager);
}

RenderResourceManager::~RenderResourceManager()
{
    // Destroy in reverse-construction order; descriptorSetManager last
    // so the pool stays alive while other managers free their sets.
    objectSSBOManager.reset();
    fontManager.reset();
    environmentResourceManager.reset();
    textureManager.reset();
    cameraBufferManager.reset();
    meshManager.reset();
    descriptorSetManager.reset();
}

DescriptorSetManager& RenderResourceManager::getDescriptorSetManager()
{
    return *descriptorSetManager;
}

mesh_id_type RenderResourceManager::realizeStaticGeometry(std::shared_ptr<const GtsRealizedGeometry> geometry)
{
    return meshManager->realizeGeometry(std::move(geometry));
}

mesh_id_type RenderResourceManager::requestMesh(const std::string& path)
{
    return meshManager->loadMesh(path);
}

const std::vector<gts::rendering::SubmeshAssetData>* RenderResourceManager::getMeshSubmeshes(mesh_id_type id)
{
    const MeshResource* mesh = meshManager->getMesh(id);
    return mesh != nullptr ? &mesh->submeshes : nullptr;
}

mesh_id_type RenderResourceManager::getSharedQuadMesh(float w, float h)
{
    return meshManager->getOrCreateQuadMesh(w, h);
}

const MeshResource* RenderResourceManager::getMesh(mesh_id_type id) const
{
    return meshManager->getMesh(id);
}

mesh_id_type RenderResourceManager::uploadProceduralMesh(mesh_id_type                        existingId,
                                                         const std::vector<GtsStaticVertex>& vertices,
                                                         const std::vector<uint32_t>&        indices,
                                                         VertexAttributeFlags                sourceAttributes)
{
    return meshManager->uploadProceduralMesh(existingId, vertices, indices, sourceAttributes);
}

void RenderResourceManager::releaseProceduralMesh(mesh_id_type id)
{
    meshManager->destroyProceduralMesh(id);
}

void RenderResourceManager::beginProceduralMeshUpdateBatch(uint32_t meshCount)
{
    meshManager->beginProceduralMeshUpdateBatch(meshCount);
}

void RenderResourceManager::endProceduralMeshUpdateBatch()
{
    meshManager->endProceduralMeshUpdateBatch();
}

ProceduralMeshUploadMetrics RenderResourceManager::takeProceduralMeshUploadMetrics()
{
    return meshManager->takeProceduralMeshUploadMetrics();
}

texture_id_type RenderResourceManager::requestTexture(const std::string& path)
{
    return textureManager->loadTexture(path);
}

texture_id_type RenderResourceManager::requestTexture(const std::string& path, TextureColorSpace colorSpace)
{
    return textureManager->loadTexture(path, false, false, colorSpace);
}

texture_id_type RenderResourceManager::requestMemoryTexture(std::shared_ptr<const GtsDecodedImage> image,
                                                            TextureColorSpace                      colorSpace)
{
    return textureManager->loadMemoryTexture(std::move(image), colorSpace);
}

texture_id_type RenderResourceManager::requestMaterialFallbackTexture(MaterialTextureRole role)
{
    const std::string path = GraphicsConstants::ENGINE_RESOURCES + "/textures/" + fallbackTextureNameForRole(role);
    return textureManager->loadTexture(path, false, false, textureColorSpaceForRole(role));
}

texture_id_type RenderResourceManager::requestClampedTexture(const std::string& path)
{
    return textureManager->loadTexture(path, false, true);
}

texture_id_type RenderResourceManager::requestPixelTexture(const std::string& path)
{
    return textureManager->loadTexture(path, true);
}

texture_id_type RenderResourceManager::requestPixelTexture(const std::string& path, TextureColorSpace colorSpace)
{
    return textureManager->loadTexture(path, true, false, colorSpace);
}

TextureDimensions RenderResourceManager::getTextureDimensions(texture_id_type id) const
{
    if (!textureManager)
        return {};

    return textureManager->getTextureDimensions(id);
}

const TextureResource* RenderResourceManager::getTexture(texture_id_type id) const
{
    return textureManager->getTexture(id);
}

const std::vector<VkDescriptorSet>*
RenderResourceManager::getMaterialTextureDescriptorSets(const MaterialTextureIds& textures)
{
    return textureManager->getMaterialTextureDescriptorSets(textures);
}

const std::vector<VkDescriptorSet>*
RenderResourceManager::getEnvironmentTextureDescriptorSets(const gts::rendering::EnvironmentFrameData& environment)
{
    return environmentResourceManager->getEnvironmentDescriptorSets(environment);
}

texture_id_type RenderResourceManager::registerSampledImageTexture(
    const std::string& key, VkImageView imageView, VkSampler sampler, VkImageLayout imageLayout, int width, int height)
{
    return textureManager->registerSampledImage(key, imageView, sampler, imageLayout, width, height);
}

void RenderResourceManager::unregisterTexture(texture_id_type id)
{
    textureManager->unregisterTexture(id);
}

font_id_type RenderResourceManager::requestFont(const std::string& path)
{
    return fontManager->loadFont(path);
}

const BitmapFont* RenderResourceManager::getFont(font_id_type id) const
{
    return fontManager->getFont(id);
}

view_id_type RenderResourceManager::requestCameraBuffer()
{
    return cameraBufferManager->createView();
}

void RenderResourceManager::releaseCameraBuffer(view_id_type id)
{
    cameraBufferManager->destroyView(id);
}

void RenderResourceManager::uploadCameraView(view_id_type id, const glm::mat4& view, const glm::mat4& proj)
{
    cameraBufferManager->uploadView(id, view, proj);
}

void RenderResourceManager::uploadCameraViewFrame(uint32_t                                 frameIndex,
                                                  view_id_type                             id,
                                                  const glm::mat4&                         view,
                                                  const glm::mat4&                         proj,
                                                  const glm::vec3&                         cameraWorldPosition,
                                                  const gts::rendering::LightingFrameData& lighting)
{
    cameraBufferManager->uploadViewFrame(frameIndex, id, view, proj, cameraWorldPosition, lighting);
}

const CameraBufferResource* RenderResourceManager::getCameraView(view_id_type id) const
{
    return cameraBufferManager->getView(id);
}

ssbo_id_type RenderResourceManager::requestObjectSlot()
{
    return objectSSBOManager->requestSlot();
}

void RenderResourceManager::releaseObjectSlot(ssbo_id_type slot)
{
    objectSSBOManager->releaseSlot(slot);
}

bool RenderResourceManager::writeObjectSlot(uint32_t frameIndex, ssbo_id_type slot, const ObjectUBO& data)
{
    return objectSSBOManager->writeSlot(frameIndex, slot, data);
}

uint32_t RenderResourceManager::writeObjectSlotAllFrames(ssbo_id_type slot, const ObjectUBO& data)
{
    return objectSSBOManager->writeSlotAllFrames(slot, data);
}

uint32_t
RenderResourceManager::writeObjectDataAllFrames(ssbo_id_type slot, const glm::mat4& model, const glm::vec4& uvTransform)
{
    return objectSSBOManager->writeSlotObjectDataAllFrames(slot, model, uvTransform);
}

uint32_t RenderResourceManager::writeObjectDataForFrameAndMarkStale(uint32_t         frameIndex,
                                                                    ssbo_id_type     slot,
                                                                    const glm::mat4& model,
                                                                    const glm::vec4& uvTransform)
{
    return objectSSBOManager->writeSlotObjectDataForFrameAndMarkStale(frameIndex, slot, model, uvTransform);
}

uint32_t RenderResourceManager::writePendingObjectDataForFrame(uint32_t frameIndex)
{
    return objectSSBOManager->writePendingSlotsForFrame(frameIndex);
}

void RenderResourceManager::flushObjectSSBO(uint32_t frameIndex)
{
    objectSSBOManager->flushFrame(frameIndex);
}

void RenderResourceManager::flushAllObjectSSBO()
{
    objectSSBOManager->flushAllFrames();
}

VkDescriptorSet RenderResourceManager::getObjectSSBODescriptorSet(uint32_t frameIndex)
{
    return objectSSBOManager->getDescriptorSet(frameIndex);
}
