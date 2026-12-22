#include "ToolPreviewSceneSetup.h"
#include "ParticlePreviewWorld.h"
#include "RendererExecutionInputs.h"
#include "RenderingControllerContext.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "CameraDescriptionComponent.h"
#include "CameraBindingLifecycle.h"
#include "CameraBindingSystem.h"
#include "CameraGpuComponent.h"
#include "CameraGpuSystem.h"
#include "CameraLifecycleSystem.h"
#include "ActiveCameraViewSystem.h"
#include "DynamicMeshComponent.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EditorPreviewRenderData.h"
#include "EngineToolViewportCameraControl.h"
#include "FrustumCullingStrategy.h"
#include "GlmConfig.h"
#include "IResourceProvider.h"
#include "MaterialReferenceHelpers.h"
#include "ParticleEffectAsset.h"
#include "ParticleEffectComponent.h"
#include "ParticleEffectRuntimeComponent.h"
#include "ParticleFrameData.h"
#include "RenderPipeline.h"
#include "RendererGeometrySceneFeature.h"
#include "RendererParticleSceneFeature.h"
#include "TimeContext.h"
#include "TransformComponent.h"
#include "TransformDirtyHelpers.h"
#include "TransformSceneFeature.h"
#include "GtsStaticVertex.h"

namespace gts::tools
{
    ParticlePreviewWorld::ParticlePreviewWorld(gts::rendering::RendererExecutionInputs inExecution)
        : execution(std::move(inExecution)), renderPipeline(std::make_unique<FrustumCullingStrategy>(true))
    {
    }

    ParticlePreviewWorld::~ParticlePreviewWorld() = default;

    void ParticlePreviewWorld::ensure(IResourceProvider* resources)
    {
        if (installed || resources == nullptr)
            return;

        resourceProvider = resources;
        gts::transform::installTransformFeature(world, execution.defaultSelection, execution.preparation);
        gts::rendering::installRendererGeometrySceneFeature(world, resources, execution);
        installPreviewCameraSystems(world, *resources, execution);
        gts::rendering::installRendererParticleSceneFeature(world, execution);
        installed = true;

        createCamera();
        effectEntity = world.createEntity();
        world.addComponent(effectEntity, TransformComponent{});
        world.addComponent(effectEntity, ParticleEffectRuntimeComponent{});
        const Entity gridEntity = world.createEntity();

        DynamicMeshComponent mesh;
        const int            halfCells = 6;
        const float          extent    = static_cast<float>(halfCells);
        const float          thickness = 0.0120f;
        {
            const float     extent = 2.85f;
            const float     y      = -0.035f;
            const glm::vec3 color{0.020f, 0.027f, 0.036f};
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
            if (i == 0)
                continue;
            const float     p = static_cast<float>(i);
            const glm::vec3 color{0.050f, 0.065f, 0.080f};
            appendPreviewGridLine(mesh.vertices, mesh.indices, {-extent, 0.0f, p}, {extent, 0.0f, p}, thickness, color);
            appendPreviewGridLine(mesh.vertices, mesh.indices, {p, 0.0f, -extent}, {p, 0.0f, extent}, thickness, color);
        }
        appendPreviewGridLine(mesh.vertices,
                              mesh.indices,
                              {0.0f, 0.012f, 0.0f},
                              {0.8f, 0.012f, 0.0f},
                              thickness,
                              {0.110f, 0.200f, 0.360f});
        appendPreviewGridLine(mesh.vertices,
                              mesh.indices,
                              {0.0f, 0.016f, 0.0f},
                              {0.0f, 0.016f, 0.8f},
                              thickness,
                              {0.130f, 0.270f, 0.200f});

        gts::rendering::SurfaceMaterialDescriptor material;
        material.baseColor       = {1.0f, 1.0f, 1.0f, 1.0f};
        material.vertexColorOnly = true;
        material.doubleSided     = true;
        material.depthWrite      = true;

        TransformComponent transform;
        world.addComponent(gridEntity, transform);
        world.addComponent(gridEntity, mesh);
        world.addComponent(gridEntity, gts::rendering::sharedSurfaceMaterialReference(world, material));
    }

    void ParticlePreviewWorld::destroy()
    {
        effectEntity = INVALID_ENTITY;
        resetPending = true;
        cameraEntity = INVALID_ENTITY;
        currentPath.clear();
        cameraState = {};
        world.clear();
        renderPipeline.resetSceneState();
        installed        = false;
        resourceProvider = nullptr;
    }

    void ParticlePreviewWorld::syncAsset(const std::string& path, const ParticleEffectAsset& asset)
    {
        if (!installed || (!resetPending && path == currentPath))
            return;

        if (path != currentPath)
            cameraState = {};
        currentPath = path;
        world.getComponent<ParticleEffectRuntimeComponent>(effectEntity).bind(asset, {}, 1u);
        resetPending = false;
    }

    void ParticlePreviewWorld::resetSimulation()
    {
        resetPending = true;
    }

    EditorPreviewRenderData ParticlePreviewWorld::buildFrame(const ParticleEffectAsset&             asset,
                                                             float                                  dt,
                                                             bool                                   playing,
                                                             float                                  playbackTimeScale,
                                                             uint32_t                               width,
                                                             uint32_t                               height,
                                                             const EngineToolInputCaptureComponent* inputCapture)
    {
        EditorPreviewRenderData data;
        if (!installed || resourceProvider == nullptr)
            return data;

        const glm::vec3 defaultTarget   = asset.preview.cameraTarget;
        glm::vec3       defaultPosition = asset.preview.cameraPosition;
        if (glm::dot(defaultPosition - defaultTarget, defaultPosition - defaultTarget) <= 0.000001f)
            defaultPosition = defaultTarget + glm::vec3(0.0f, 1.0f, 4.0f);

        const float defaultDistance = std::max(0.001f, glm::length(defaultPosition - defaultTarget));
        if (!cameraState.initialized)
        {
            resetOrbitCamera(
                cameraState, defaultPosition, defaultTarget, 0.12f, std::max(12.0f, defaultDistance * 6.0f));
        }
        else
        {
            cameraState.minDistance = 0.12f;
            cameraState.maxDistance = std::max(12.0f, defaultDistance * 6.0f);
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
        camera.aspectRatio        = static_cast<float>(std::max(1u, width)) / static_cast<float>(std::max(1u, height));
        camera.active             = true;
        const bool playbackPaused = !playing;
        for (auto& layer : world.getComponent<ParticleEffectRuntimeComponent>(effectEntity).layers)
        {
            layer.runtime.playbackTimeScale = playbackTimeScale;
            layer.runtime.playbackPaused    = playbackPaused;
        }

        TimeContext previewTime;
        previewTime.unscaledDeltaTime = std::clamp(dt, 0.0f, 0.1f);
        previewTime.deltaTime         = playing ? previewTime.unscaledDeltaTime * playbackTimeScale : 0.0f;
        previewTime.timeScale         = playbackTimeScale;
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
        if (world.hasAny<ParticleFrameDataComponent>())
            data.particleData = world.getSingleton<ParticleFrameDataComponent>().frameData;
        return data;
    }

    void ParticlePreviewWorld::createCamera()
    {
        cameraEntity = world.createEntity();

        TransformComponent transform;
        transform.position = {0.0f, 1.0f, 4.0f};

        CameraDescriptionComponent camera;
        camera.target      = {0.0f, 0.6f, 0.0f};
        camera.up          = {0.0f, 1.0f, 0.0f};
        camera.fov         = glm::radians(48.0f);
        camera.nearClip    = 0.05f;
        camera.farClip     = 250.0f;
        camera.aspectRatio = 1.0f;
        camera.active      = true;

        world.addComponent(cameraEntity, transform);
        world.addComponent(cameraEntity, camera);
    }
} // namespace gts::tools
