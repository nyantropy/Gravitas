#include "CameraBufferResource.h"
#include "GtsRealizedGeometry.h"
#include "VulkanSkinnedSceneRenderer.h"
#include <algorithm>
#include <filesystem>
#include <span>
#include <stdexcept>
#include "GtsClothDeformation.h"
#include "GtsModelCloth.h"
#include "GtsSkinPalette.h"
#include "VulkanPipelineConfig.h"
#include "VulkanSkinnedVertexDescription.h"
#include "VulkanPipeline.h"
#include "VulkanSkinnedMeshResource.h"
#include "VulkanSkinPaletteBuffer.h"
#include "VulkanSkinningBuffer.h"
#include "RenderResourceManager.h"
#include "DescriptorSetManager.h"
#include "VulkanBackendContext.h"
#include "VulkanSceneMaterialPushConstants.h"

namespace
{
    // Model-space corrections in prepared vertex order, shared by every primitive and view of this pose.
    // The shader derives them from these immutable bindings and the current particle positions.
    struct ClothBinding
    {
        glm::uvec3 particles{};
        glm::vec4  weights{};
        glm::vec3  offset{};
        glm::vec3  restX{};
        glm::vec3  restZ{};
    };
} // namespace

struct VulkanSkinnedSceneRenderer::Geometry
{
    std::shared_ptr<const GtsRealizedGeometry> source;
    std::unique_ptr<VulkanSkinnedMeshResource> mesh;
    std::unique_ptr<VulkanSkinningBuffer>      clothBindings;
};
struct VulkanSkinnedSceneRenderer::Placement
{
    explicit Placement(RenderResourceManager& resources);
    std::weak_ptr<const void>             owner;
    std::unique_ptr<VulkanSkinningBuffer> objectIndex;
    RenderResourceManager&                resources;
    ssbo_id_type                          objectSlot = 0;
    bool                                  ownsSlot   = false;
    ~Placement();
};
struct VulkanSkinnedSceneRenderer::Palette
{
    std::weak_ptr<const void>                owner;
    std::unique_ptr<VulkanSkinPaletteBuffer> buffer;
};

VulkanSkinnedSceneRenderer::Placement::Placement(RenderResourceManager& resources) : resources(resources) {}
VulkanSkinnedSceneRenderer::Placement::~Placement()
{
    if (ownsSlot)
        resources.releaseObjectSlot(objectSlot);
}
VulkanSkinnedSceneRenderer::~VulkanSkinnedSceneRenderer() = default;
uint32_t VulkanSkinnedSceneRenderer::getDrawCalls() const
{
    return drawCalls;
}
uint32_t VulkanSkinnedSceneRenderer::getTriangleCount() const
{
    return triangles;
}
bool VulkanSkinnedSceneRenderer::hasDraws(uint32_t frame) const
{
    return std::ranges::any_of(frames.at(frame), &Draw::cameraVisible);
}

VulkanSkinnedSceneRenderer::VulkanSkinnedSceneRenderer(VulkanBackendContext&  context,
                                                       DescriptorSetManager&  descriptors,
                                                       RenderResourceManager& resources,
                                                       VkRenderPass           renderPass)
    : context(context), descriptors(descriptors), resources(resources), renderPass(renderPass)
{
    // A zero stride broadcasts a single identity correction for ordinary skinned meshes.
    const ClothBinding identity{};
    identityBinding = std::make_unique<VulkanSkinningBuffer>(
        context.device(), context.physicalDevice(), sizeof(identity), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    identityBinding->write(&identity, sizeof(identity));
}

uint32_t VulkanSkinnedSceneRenderer::prepare(const GtsModelFrameData& data, uint32_t frame)
{
    cameras.at(frame) = data.cameraViewID;
    drawCalls = triangles = 0;
    std::vector<Draw> next;
    uint32_t          shadowFaces = 0;
    struct Upload
    {
        const GtsSkinPalette*                   skin = nullptr;
        std::vector<const GtsClothDeformation*> cloth;
    };
    std::map<Key, Upload> uploads;
    for (const auto& draw : data.skinnedDraws)
    {
        if (!draw.geometry || !draw.geometry->skinnedMesh() || !draw.palette || !draw.occurrenceOwner ||
            draw.primitiveIndex >= draw.geometry->primitives().size())
            throw std::runtime_error("Skinned render resource: incomplete extracted draw");
        if (!data.cameraViewID)
            throw std::runtime_error("Skinned draw requires an active camera");
        auto& geometry = geometries[draw.geometry.get()];
        if (!geometry)
        {
            auto created    = std::make_shared<Geometry>();
            created->source = draw.geometry;
            created->mesh   = std::make_unique<VulkanSkinnedMeshResource>(context, *draw.geometry->skinnedMesh());
            geometry        = std::move(created);
        }
        const Key placementKey{draw.occurrenceOwner.get(), draw.occurrenceIndex};
        auto&     placement = placements[placementKey];
        if (placement && placement->owner.lock() != draw.occurrenceOwner)
            placement.reset();
        if (!placement)
        {
            auto created         = std::make_shared<Placement>(resources);
            created->owner       = draw.occurrenceOwner;
            created->objectSlot  = resources.requestObjectSlot();
            created->ownsSlot    = true;
            created->objectIndex = std::make_unique<VulkanSkinningBuffer>(
                context.device(), context.physicalDevice(), sizeof(uint32_t), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
            const uint32_t slot = created->objectSlot;
            created->objectIndex->write(&slot, sizeof(slot));
            placement = std::move(created);
        }
        const Key paletteKey{draw.occurrenceOwner.get(), draw.paletteSlot};
        auto&     palette = palettes[paletteKey];
        if (palette && palette->owner.lock() != draw.occurrenceOwner)
            palette.reset();
        if (!palette)
        {
            auto created    = std::make_shared<Palette>();
            created->owner  = draw.occurrenceOwner;
            created->buffer = std::make_unique<VulkanSkinPaletteBuffer>(
                context.device(), context.physicalDevice(), GraphicsConstants::MAX_FRAMES_IN_FLIGHT);
            palette = std::move(created);
        }
        auto& upload           = uploads[paletteKey];
        upload.skin            = draw.palette.get();
        VkBuffer clothBindings = VK_NULL_HANDLE;
        if (draw.cloth)
        {
            if (std::ranges::find(upload.cloth, draw.cloth.get()) == upload.cloth.end())
                upload.cloth.push_back(draw.cloth.get());
            if (!geometry->clothBindings)
            {
                const auto& garment = *draw.cloth->garment;
                if (garment.bindings.size() != draw.geometry->skinnedMesh()->vertices.size())
                    throw std::runtime_error("Cloth bindings must cover the entire skinned mesh");

                // Palette entries are vec4s. Four columns per joint precede the fixed particle ranges.
                const uint32_t base =
                    4 * static_cast<uint32_t>(draw.palette->matrices.size()) + draw.cloth->firstParticle;
                std::vector<ClothBinding> vertices;
                vertices.reserve(garment.bindings.size());
                for (const auto& binding : garment.bindings)
                {
                    const auto& triangle = garment.triangles[binding.triangle];
                    auto&       vertex   = vertices.emplace_back();
                    vertex.particles     = triangle + base;
                    vertex.weights       = {binding.barycentric, binding.influence};
                    vertex.offset        = binding.offset;
                    const auto a         = garment.particles[triangle.x].position;
                    const auto edge      = garment.particles[triangle.y].position - a;
                    const auto side      = garment.particles[triangle.z].position - a;
                    const auto normal    = glm::cross(edge, side);
                    if (glm::dot(normal, normal) > 1e-10f * glm::dot(edge, edge) * glm::dot(side, side))
                    {
                        vertex.restX = glm::normalize(edge);
                        vertex.restZ = glm::normalize(normal);
                    }
                }
                geometry->clothBindings = std::make_unique<VulkanSkinningBuffer>(
                    context, std::as_bytes(std::span(vertices)), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
            }
            clothBindings = geometry->clothBindings->handle();
        }
        resources.writeModelObject(frame, placement->objectSlot, draw);
        shadowFaces |= draw.shadowFaces;
        auto material = draw.material;
        if (!draw.cameraVisible)
        {
            next.push_back({geometry,
                            placement,
                            palette,
                            material,
                            draw.colorSource,
                            draw.primitiveIndex,
                            clothBindings,
                            VK_NULL_HANDLE,
                            false,
                            draw.shadowFaces});
            continue;
        }
        auto fallback = [&](texture_id_type& texture, MaterialTextureRole role)
        {
            if (!texture)
                texture = resources.requestMaterialFallbackTexture(role);
        };
        fallback(material.textures.baseColor, MaterialTextureRole::BaseColor);
        fallback(material.textures.metallicRoughness, MaterialTextureRole::MetallicRoughness);
        fallback(material.textures.normal, MaterialTextureRole::Normal);
        fallback(material.textures.ambientOcclusion, MaterialTextureRole::AmbientOcclusion);
        fallback(material.textures.emissive, MaterialTextureRole::Emissive);
        fallback(material.textures.toonRamp, MaterialTextureRole::ToonRamp);
        const auto* textureSets = resources.getMaterialTextureDescriptorSets(material.textures);
        if (!textureSets)
            throw std::runtime_error("Skinned render resource: material descriptors unavailable");
        next.push_back({geometry,
                        placement,
                        palette,
                        material,
                        draw.colorSource,
                        draw.primitiveIndex,
                        clothBindings,
                        textureSets->at(frame),
                        true,
                        draw.shadowFaces});
    }
    for (const auto& [key, upload] : uploads)
        palettes.at(key)->buffer->update(frame, *upload.skin, upload.cloth);
    frames.at(frame).swap(next);
    std::erase_if(placements,
                  [](const auto& entry)
                  {
                      return !entry.second || entry.second->owner.expired();
                  });
    std::erase_if(palettes,
                  [](const auto& entry)
                  {
                      return !entry.second || entry.second->owner.expired();
                  });
    return shadowFaces;
}

void VulkanSkinnedSceneRenderer::configureSkinning(VulkanPipelineConfig& config, const Draw& draw) const
{
    // Retains the caller's scene fragment/material/raster/depth configuration.
    const auto&                 sceneLayouts  = descriptors.getDescriptorSetLayouts();
    const VkDescriptorSetLayout paletteLayout = draw.palette->buffer->layout();
    if (!paletteLayout)
        throw std::invalid_argument("Skinned pipeline requires a palette layout");
    for (const auto layout : sceneLayouts)
        if (!layout)
            throw std::invalid_argument("Skinned pipeline requires all four scene descriptor layouts");
    config.vertexBindings = {
        VulkanSkinnedVertexDescription::getBindingDescription(),
        {1, sizeof(uint32_t), VK_VERTEX_INPUT_RATE_INSTANCE},
        {2, draw.clothBindings ? static_cast<uint32_t>(sizeof(ClothBinding)) : 0u, VK_VERTEX_INPUT_RATE_VERTEX}};
    const auto attributes = VulkanSkinnedVertexDescription::getAttributeDescriptions();
    config.vertexAttributes.assign(attributes.begin(), attributes.end());
    config.vertexAttributes.push_back({7, 1, VK_FORMAT_R32_UINT, 0});
    config.vertexAttributes.push_back({8, 2, VK_FORMAT_R32G32B32_UINT, offsetof(ClothBinding, particles)});
    config.vertexAttributes.push_back({9, 2, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(ClothBinding, weights)});
    config.vertexAttributes.push_back({10, 2, VK_FORMAT_R32G32B32_SFLOAT, offsetof(ClothBinding, offset)});
    config.vertexAttributes.push_back({11, 2, VK_FORMAT_R32G32B32_SFLOAT, offsetof(ClothBinding, restX)});
    config.vertexAttributes.push_back({12, 2, VK_FORMAT_R32G32B32_SFLOAT, offsetof(ClothBinding, restZ)});
    config.descriptorSetLayouts.assign(sceneLayouts.begin(), sceneLayouts.end());
    config.descriptorSetLayouts.push_back(paletteLayout);
}

void VulkanSkinnedSceneRenderer::drawPrimitive(VkCommandBuffer  command,
                                               VkPipelineLayout layout,
                                               uint32_t         frame,
                                               const Draw&      draw) const
{
    const VkBuffer         clothBindings = draw.clothBindings ? draw.clothBindings : identityBinding->handle();
    constexpr VkDeviceSize offset        = 0;
    vkCmdBindVertexBuffers(command, 2, 1, &clothBindings, &offset);
    draw.geometry->mesh->drawPrimitive(
        command, layout, *draw.palette->buffer, frame, draw.primitive, draw.placement->objectIndex->handle());
}

void VulkanSkinnedSceneRenderer::recordShadow(
    VkCommandBuffer command, uint32_t frame, VkRenderPass pass, uint32_t face, const glm::mat4& viewProjection)
{
    VulkanPipeline* bound = nullptr;
    for (const auto& draw : frames.at(frame))
    {
        if (!(draw.shadowFaces & face))
            continue;
        auto& pipeline = shadowPipelines[draw.clothBindings != VK_NULL_HANDLE];
        if (!pipeline)
        {
            auto config = VulkanPipelineConfig::shadow(pass, GraphicsConstants::SKINNED_SHADOW_V_SHADER_PATH);
            configureSkinning(config, draw);
            std::erase_if(config.vertexAttributes,
                          [](const auto& attribute)
                          {
                              return attribute.location >= 1 && attribute.location <= 4;
                          });
            pipeline = std::make_unique<VulkanPipeline>(context, descriptors, config);
        }
        const auto layout = pipeline->getPipelineLayout();
        if (bound != pipeline.get())
        {
            bound              = pipeline.get();
            const auto objects = resources.getObjectSSBODescriptorSet(frame);
            vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_GRAPHICS, bound->getPipeline());
            vkCmdBindDescriptorSets(command, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 1, 1, &objects, 0, nullptr);
            vkCmdPushConstants(command, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(glm::mat4), &viewProjection);
        }
        drawPrimitive(command, layout, frame, draw);
    }
}

void VulkanSkinnedSceneRenderer::record(VkCommandBuffer command, uint32_t frame)
{
    if (!hasDraws(frame))
        return;
    const auto* cameraResource = resources.getCameraView(cameras.at(frame));
    if (!cameraResource)
        throw std::runtime_error("Skinned camera resource is unavailable");
    const auto* environment = resources.getEnvironmentTextureDescriptorSets(cameraResource->environment);
    if (!environment)
        throw std::runtime_error("Skinned environment descriptors unavailable");
    for (const auto& draw : frames.at(frame))
    {
        if (!draw.cameraVisible)
            continue;
        const auto& mesh     = *draw.geometry->mesh;
        const auto& material = draw.material;
        const auto& range    = mesh.primitives().at(draw.primitive);
        // This first character uses opaque scalar materials. Other queues need joint
        // static/skinned sorting; reject them explicitly until that policy is added.
        if (material.renderState.alphaMode != MaterialAlphaMode::Opaque || !material.renderState.depthWrite)
            throw std::runtime_error("Skinned scene submission currently requires opaque depth-writing materials");
        if (material.shaderFamily == MaterialShaderFamily::Water)
            throw std::runtime_error("Water surfaces require rigid geometry");
        const auto key = std::make_tuple(
            material.shaderFamily, material.renderState.doubleSided, draw.clothBindings != VK_NULL_HANDLE);
        auto& result = pipelines[key];
        if (!result)
        {
            VulkanPipelineConfig config;
            config.vkRenderPass       = renderPass;
            config.fragmentShaderPath = material.shaderFamily == MaterialShaderFamily::StandardSurface
                                            ? GraphicsConstants::PBR_F_SHADER_PATH
                                            : GraphicsConstants::F_SHADER_PATH;
            config.pushConstantSize   = sizeof(VulkanSceneMaterialPushConstants);
            config.cullMode           = material.renderState.doubleSided ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT;
            config.vertexShaderPath =
                (std::filesystem::path(GraphicsConstants::V_SHADER_PATH).parent_path() / "skinned_vert.spv").string();
            configureSkinning(config, draw);
            result = std::make_unique<VulkanPipeline>(context, descriptors, config);
        }

        const auto& selected = *result;
        vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_GRAPHICS, selected.getPipeline());
        const VkDescriptorSet sets[] = {cameraResource->descriptorSets[frame],
                                        resources.getObjectSSBODescriptorSet(frame),
                                        draw.textureSet,
                                        environment->at(frame)};
        vkCmdBindDescriptorSets(
            command, VK_PIPELINE_BIND_POINT_GRAPHICS, selected.getPipelineLayout(), 0, 4, sets, 0, nullptr);
        VulkanSceneMaterialPushConstants push;
        push.materialFlags = {material.vertexColorOnly ? 1 : 0,
                              static_cast<int32_t>(material.featureFlags),
                              static_cast<int32_t>(draw.colorSource),
                              0};
        push.parameters    = material.parameters;
        vkCmdPushConstants(command, selected.getPipelineLayout(), VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), &push);
        drawPrimitive(command, selected.getPipelineLayout(), frame, draw);
        ++drawCalls;
        triangles += range.indexCount / 3;
    }
}
