#include "AssetPreviewWorld.h"

#include "RenderingControllerContext.h"
#include <utility>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "ActiveCameraViewSystem.h"
#include "AssetManifest.h"
#include "BoundsComponent.h"
#include "CameraBindingLifecycle.h"
#include "CameraBindingSystem.h"
#include "CameraDescriptionComponent.h"
#include "CameraGpuComponent.h"
#include "CameraGpuSystem.h"
#include "CameraLifecycleSystem.h"
#include "DirectionalLightComponent.h"
#include "DynamicMeshComponent.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EditorPreviewRenderData.h"
#include "EngineToolViewportCameraControl.h"
#include "FrustumCullingStrategy.h"
#include "GlmConfig.h"
#include "IResourceProvider.h"
#include "MaterialReferenceComponent.h"
#include "MaterialReferenceHelpers.h"
#include "PointLightComponent.h"
#include "RenderPipeline.h"
#include "RendererGeometrySceneFeature.h"
#include "StaticMeshComponent.h"
#include "TimeContext.h"
#include "TransformComponent.h"
#include "TransformDirtyHelpers.h"
#include "TransformSceneFeature.h"
#include "GtsStaticVertex.h"

namespace gts::tools
{
    struct AssetPreviewWorld::FramedBounds
    {
        glm::vec3 offset{0.0f};
        glm::vec3 center = {0.0f, 0.5f, 0.0f};
        float     radius = 0.75f;
    };
    AssetPreviewWorld::AssetPreviewWorld(gts::rendering::RendererExecutionInputs inExecution)
        : execution(std::move(inExecution)), renderPipeline(std::make_unique<FrustumCullingStrategy>(true))
    {
    }

    AssetPreviewWorld::~AssetPreviewWorld() = default;

    void AssetPreviewWorld::ensure(IResourceProvider* resources)
    {
        if (installed || resources == nullptr)
            return;

        resourceProvider = resources;
        gts::transform::installTransformFeature(world, execution.defaultSelection, execution.preparation);
        gts::rendering::installRendererGeometrySceneFeature(world, resources, execution);
        world.registerRemoveCallback<CameraGpuComponent>(
            [resources](ECSWorld&, Entity, CameraGpuComponent& cameraGpu)
            {
                if (cameraGpu.viewID == 0 || resources == nullptr)
                    return;

                resources->releaseCameraBuffer(cameraGpu.viewID);
                cameraGpu.viewID = 0;
            });
        world.registerAddCallback<CameraDescriptionComponent>(
            [](ECSWorld& world, Entity entity, CameraDescriptionComponent&)
            {
                gts::rendering::queueCameraRefresh(world, entity);
            });
        world.registerRemoveCallback<CameraDescriptionComponent>(
            [](ECSWorld& world, Entity entity, CameraDescriptionComponent&)
            {
                gts::rendering::queueCameraCleanup(world, entity);
            });

        world.addControllerSystem<CameraLifecycleSystem>(execution.camera);
        world.addControllerSystem<CameraGpuSystem>(execution.camera);
        world.addControllerSystem<CameraBindingSystem>(execution.camera);
        world.addControllerSystem<ActiveCameraViewSystem>(execution.camera);
        installed = true;

        createCamera();
        {
            const Entity gridEntity = world.createEntity();

            DynamicMeshComponent mesh;
            const int            halfCells = 4;
            const float          extent    = static_cast<float>(halfCells);
            const float          thickness = 0.010f;
            {
                const float     extent = 2.65f;
                const float     y      = -0.035f;
                const glm::vec3 color{0.020f, 0.026f, 0.033f};
                const uint32_t  base = static_cast<uint32_t>(mesh.vertices.size());
                mesh.vertices.push_back(
                    {.pos = {-extent, y, -extent}, .color = glm::vec4(color, 1.0f), .texCoord = {0.0f, 0.0f}});
                mesh.vertices.push_back(
                    {.pos = {extent, y, -extent}, .color = glm::vec4(color, 1.0f), .texCoord = {1.0f, 0.0f}});
                mesh.vertices.push_back(
                    {.pos = {-extent, y, extent}, .color = glm::vec4(color, 1.0f), .texCoord = {0.0f, 1.0f}});
                mesh.vertices.push_back(
                    {.pos = {extent, y, extent}, .color = glm::vec4(color, 1.0f), .texCoord = {1.0f, 1.0f}});
                mesh.indices.insert(mesh.indices.end(), {base, base + 2, base + 1, base + 1, base + 2, base + 3});
            }
            for (int i = -halfCells; i <= halfCells; ++i)
            {
                const float     p     = static_cast<float>(i);
                const glm::vec3 color = i == 0 ? glm::vec3(0.210f, 0.310f, 0.370f) : glm::vec3(0.070f, 0.088f, 0.108f);
                addLineRect(mesh.vertices, mesh.indices, {-extent, 0.0f, p}, {extent, 0.0f, p}, thickness, color);
                addLineRect(mesh.vertices, mesh.indices, {p, 0.0f, -extent}, {p, 0.0f, extent}, thickness, color);
            }

            gts::rendering::UnlitMaterialDescriptor material;
            material.baseColor       = {1.0f, 1.0f, 1.0f, 0.72f};
            material.vertexColorOnly = true;
            material.doubleSided     = true;
            material.depthWrite      = true;

            world.addComponent(gridEntity, TransformComponent{});
            world.addComponent(gridEntity, mesh);
            world.addComponent(gridEntity, gts::rendering::sharedUnlitMaterialReference(world, material));
        }
        const Entity       keyLightEntity = world.createEntity();
        TransformComponent keyTransform;
        keyTransform.rotation = {-0.58f, 0.72f, 0.0f};
        world.addComponent(keyLightEntity, keyTransform);

        DirectionalLightComponent keyLight;
        keyLight.color            = {1.0f, 0.93f, 0.82f};
        keyLight.intensity        = 2.1f;
        keyLight.ambientIntensity = 0.24f;
        keyLight.priority         = 10;
        keyLight.active           = true;
        world.addComponent(keyLightEntity, keyLight);

        const Entity       fillLightEntity = world.createEntity();
        TransformComponent fillTransform;
        fillTransform.position = {-1.8f, 1.0f, 1.4f};
        world.addComponent(fillLightEntity, fillTransform);

        PointLightComponent fillLight;
        fillLight.color     = {0.58f, 0.72f, 1.0f};
        fillLight.intensity = 0.65f;
        fillLight.range     = 4.5f;
        fillLight.priority  = 4;
        world.addComponent(fillLightEntity, fillLight);
    }

    void AssetPreviewWorld::destroy()
    {
        cameraEntity = INVALID_ENTITY;
        assetEntity  = INVALID_ENTITY;
        currentSignature.clear();
        currentManifest = {};
        cameraState     = {};
        hasAsset        = false;
        world.clear();
        renderPipeline.resetSceneState();
        installed        = false;
        resourceProvider = nullptr;
    }

    void AssetPreviewWorld::syncAsset(const std::string& manifestPath, const AssetManifest& manifest)
    {
        if (!installed || manifest.modelPath.empty())
            return;

        const std::string signature = manifestPath + "|" + manifest.modelPath + "|" + manifest.fallbackTexturePath +
                                      "|" + std::to_string(static_cast<int>(manifest.materialMode)) + "|" +
                                      vec3Signature(manifest.scale) + "|" + vec3Signature(manifest.bounds.min) + "|" +
                                      vec3Signature(manifest.bounds.max) + "|" + std::to_string(manifest.baseAtGround) +
                                      "|" + std::to_string(manifest.preview.cameraDistance);
        currentManifest             = manifest;
        hasAsset                    = true;

        if (entityAlive(assetEntity) && signature == currentSignature)
        {
            TransformComponent& transform = world.getComponent<TransformComponent>(assetEntity);
            transform                     = assetTransform(manifest);
            gts::transform::markDirty(world, assetEntity);
            if (world.hasComponent<BoundsComponent>(assetEntity))
                world.getComponent<BoundsComponent>(assetEntity) =
                    BoundsComponent{manifest.bounds.min, manifest.bounds.max};
            return;
        }

        if (assetEntity != INVALID_ENTITY && entityAlive(assetEntity))
            world.destroyEntity(assetEntity);
        assetEntity      = INVALID_ENTITY;
        currentSignature = signature;
        cameraState      = {};
        assetEntity      = world.createEntity();

        TransformComponent  transform = assetTransform(manifest);
        StaticMeshComponent mesh;
        mesh.meshPath         = resourceAssetPath(manifest.modelPath);
        mesh.useMeshMaterials = manifest.materialMode == AssetMaterialMode::CookedMeshMaterials;

        world.addComponent(assetEntity, transform);
        world.addComponent(assetEntity, mesh);
        MaterialReferenceComponent materialReference;
        if (manifest.materialMode == AssetMaterialMode::CookedMeshMaterials)
        {
            materialReference.material = gts::rendering::materialRuntime(world).defaultStandardSurfaceMaterial();
        }
        else
        {
            gts::rendering::UnlitMaterialDescriptor material;
            material.texturePath = resourceAssetPath(manifest.fallbackTexturePath);
            material.baseColor   = {1.0f, 1.0f, 1.0f, 1.0f};
            material.doubleSided = true;
            material.depthWrite  = true;
            materialReference    = gts::rendering::sharedUnlitMaterialReference(world, material);
        }
        world.addComponent(assetEntity, materialReference);
        world.addComponent(assetEntity, BoundsComponent{manifest.bounds.min, manifest.bounds.max});
        gts::transform::markDirty(world, assetEntity);
    }

    EditorPreviewRenderData AssetPreviewWorld::buildFrame(float                                  dt,
                                                          uint32_t                               width,
                                                          uint32_t                               height,
                                                          const EngineToolInputCaptureComponent* inputCapture)
    {
        EditorPreviewRenderData data;
        if (!installed || resourceProvider == nullptr || !hasAsset)
            return data;

        if (!entityAlive(cameraEntity))
            createCamera();

        const FramedBounds bounds           = framedBounds(currentManifest);
        const float        manifestDistance = std::max(0.0f, currentManifest.preview.cameraDistance);
        const float        distance         = std::max(manifestDistance, bounds.radius * 2.35f + 0.35f);
        const glm::vec3    viewDirection    = glm::normalize(glm::vec3(0.88f, 0.42f, 1.08f));

        if (!cameraState.initialized)
        {
            resetOrbitCamera(cameraState,
                             bounds.center + viewDirection * distance,
                             bounds.center,
                             std::max(0.08f, bounds.radius * 0.28f),
                             std::max(20.0f, bounds.radius * 12.0f + 4.0f));
        }
        else
        {
            cameraState.minDistance = std::max(0.08f, bounds.radius * 0.28f);
            cameraState.maxDistance = std::max(20.0f, bounds.radius * 12.0f + 4.0f);
            cameraState.distance = glm::clamp(cameraState.distance, cameraState.minDistance, cameraState.maxDistance);
        }

        if (inputCapture != nullptr)
            applyOrbitCameraInput(cameraState, *inputCapture, true);

        TransformComponent& transform = world.getComponent<TransformComponent>(cameraEntity);
        transform.position            = orbitCameraPosition(cameraState);
        gts::transform::markDirty(world, cameraEntity);

        CameraDescriptionComponent& camera = world.getComponent<CameraDescriptionComponent>(cameraEntity);
        camera.target                      = cameraState.target;
        camera.up                          = {0.0f, 1.0f, 0.0f};
        camera.fov                         = glm::radians(54.0f);
        camera.nearClip                    = std::max(0.01f, cameraState.distance - bounds.radius * 4.0f);
        camera.farClip                     = std::max(30.0f, cameraState.distance + bounds.radius * 5.0f);
        camera.aspectRatio = static_cast<float>(std::max(1u, width)) / static_cast<float>(std::max(1u, height));
        camera.active      = true;

        TimeContext previewTime;
        previewTime.unscaledDeltaTime = std::clamp(dt, 0.0f, 0.1f);
        previewTime.deltaTime         = previewTime.unscaledDeltaTime;
        previewTime.timeScale         = 1.0f;
        previewTime.frame             = ++frame;

        EcsControllerContext previewCtx{.world = world, .frameData = {}};
        auto&                rendering = gts::rendering::controllerContext(previewCtx);
        rendering.resources            = resourceProvider;
        previewCtx.time                = &previewTime;
        rendering.windowPixelWidth     = static_cast<float>(std::max(1u, width));
        rendering.windowPixelHeight    = static_cast<float>(std::max(1u, height));
        rendering.windowAspectRatio =
            static_cast<float>(std::max(1u, width)) / static_cast<float>(std::max(1u, height));
        rendering.sceneViewportPixelWidth  = rendering.windowPixelWidth;
        rendering.sceneViewportPixelHeight = rendering.windowPixelHeight;
        rendering.sceneViewportAspectRatio = rendering.windowAspectRatio;

        world.updateControllers(previewCtx);

        const std::vector<RenderCommand>& commands = renderPipeline.build(world);
        data.enabled                               = true;
        data.width                                 = std::max(1u, width);
        data.height                                = std::max(1u, height);
        data.viewport          = RenderViewportRect::full(static_cast<int>(data.width), static_cast<int>(data.height));
        data.renderList        = commands;
        data.materialFrameData = renderPipeline.getLatestSnapshot().materialFrameData;
        data.objectUploads     = renderPipeline.getLatestSnapshot().objectUploads;
        data.cameraUploads     = renderPipeline.getLatestSnapshot().cameraUploads;
        data.particleData      = {};
        return data;
    }

    void AssetPreviewWorld::createCamera()
    {
        cameraEntity = world.createEntity();

        TransformComponent transform;
        transform.position = {1.8f, 1.25f, 2.4f};

        CameraDescriptionComponent camera;
        camera.target      = {0.0f, 0.55f, 0.0f};
        camera.up          = {0.0f, 1.0f, 0.0f};
        camera.fov         = glm::radians(54.0f);
        camera.nearClip    = 0.03f;
        camera.farClip     = 120.0f;
        camera.aspectRatio = 1.0f;
        camera.active      = true;

        world.addComponent(cameraEntity, transform);
        world.addComponent(cameraEntity, camera);
    }

    void AssetPreviewWorld::addLineRect(std::vector<GtsStaticVertex>& vertices,
                                        std::vector<uint32_t>&        indices,
                                        glm::vec3                     a,
                                        glm::vec3                     b,
                                        float                         thickness,
                                        glm::vec3                     color)
    {
        glm::vec3 direction = b - a;
        if (glm::dot(direction, direction) <= 0.000001f)
            return;

        direction        = glm::normalize(direction);
        glm::vec3 normal = glm::normalize(glm::cross(direction, glm::vec3(0.0f, 1.0f, 0.0f)));
        normal *= thickness * 0.5f;

        const uint32_t base = static_cast<uint32_t>(vertices.size());
        vertices.push_back({.pos = a - normal, .color = glm::vec4(color, 1.0f), .texCoord = {0.0f, 0.0f}});
        vertices.push_back({.pos = a + normal, .color = glm::vec4(color, 1.0f), .texCoord = {1.0f, 0.0f}});
        vertices.push_back({.pos = b - normal, .color = glm::vec4(color, 1.0f), .texCoord = {0.0f, 1.0f}});
        vertices.push_back({.pos = b + normal, .color = glm::vec4(color, 1.0f), .texCoord = {1.0f, 1.0f}});
        indices.insert(indices.end(), {base, base + 2, base + 1, base + 1, base + 2, base + 3});
    }

    TransformComponent AssetPreviewWorld::assetTransform(const AssetManifest& manifest)
    {
        TransformComponent transform;
        transform.scale    = manifest.scale;
        transform.position = framedBounds(manifest).offset;
        return transform;
    }

    AssetPreviewWorld::FramedBounds AssetPreviewWorld::framedBounds(const AssetManifest& manifest)
    {
        const glm::vec3 scaledMin =
            glm::min(manifest.bounds.min * manifest.scale, manifest.bounds.max * manifest.scale);
        const glm::vec3 scaledMax =
            glm::max(manifest.bounds.min * manifest.scale, manifest.bounds.max * manifest.scale);
        const glm::vec3 center = (scaledMin + scaledMax) * 0.5f;

        glm::vec3 offset = {-center.x, -center.y, -center.z};
        if (manifest.baseAtGround)
            offset.y = -scaledMin.y;

        FramedBounds bounds;
        bounds.offset             = offset;
        const glm::vec3 framedMin = scaledMin + offset;
        const glm::vec3 framedMax = scaledMax + offset;
        bounds.center             = (framedMin + framedMax) * 0.5f;

        const glm::vec3 size = glm::max(framedMax - framedMin, glm::vec3(0.10f, 0.10f, 0.10f));
        bounds.radius        = std::max(0.35f, glm::length(size) * 0.5f);
        return bounds;
    }

    std::string AssetPreviewWorld::resourceAssetPath(const std::string& logicalPath)
    {
        if (logicalPath.empty())
            return {};

        const std::filesystem::path path(logicalPath);
        if (path.is_absolute())
            return path.generic_string();

        const std::string normalized = path.lexically_normal().generic_string();
        if (normalized.rfind("resources/", 0) == 0 || normalized.rfind("./", 0) == 0 || normalized.rfind("../", 0) == 0)
        {
            return normalized;
        }

        return (std::filesystem::path("resources/assets") / normalized).generic_string();
    }

    std::string AssetPreviewWorld::vec3Signature(const glm::vec3& value)
    {
        return std::to_string(value.x) + "," + std::to_string(value.y) + "," + std::to_string(value.z);
    }

    bool AssetPreviewWorld::entityAlive(Entity entity) const
    {
        return entity != INVALID_ENTITY && world.hasComponent<TransformComponent>(entity);
    }
} // namespace gts::tools
