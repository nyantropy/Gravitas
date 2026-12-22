#include "ToolPreviewSceneSetup.h"
#include "ParticlePreviewWorld.h"
#include "RendererExecutionInputs.h"
#include "RenderingControllerContext.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>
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
#include "ParticleEmitterComponent.h"
#include "ParticleEmitterRuntimeComponent.h"
#include "ParticleFrameData.h"
#include "ParticleProgramCompiler.h"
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
        material.baseColor       = {1.0f, 1.0f, 1.0f, 0.72f};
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
        emitterEntities.clear();
        cameraEntity = INVALID_ENTITY;
        currentPath.clear();
        cameraState = {};
        world.clear();
        renderPipeline.resetSceneState();
        installed        = false;
        resourceProvider = nullptr;
    }

    void ParticlePreviewWorld::syncAsset(const std::string&         path,
                                         const ParticleEffectAsset& asset,
                                         float                      playbackTimeScale,
                                         bool                       playbackPaused)
    {
        if (path != currentPath)
            cameraState = {};
        currentPath = path;
        for (auto it = emitterEntities.begin(); it != emitterEntities.end();)
        {
            const bool exists = std::any_of(asset.emitters.begin(),
                                            asset.emitters.end(),
                                            [&](const ParticleEffectEmitter& emitter)
                                            {
                                                return emitter.stableId == it->first && emitter.descriptor.enabled &&
                                                       emitter.compiledProgram.valid;
                                            });
            if (exists)
            {
                ++it;
                continue;
            }

            if (entityAlive(it->second))
                world.destroyEntity(it->second);
            it = emitterEntities.erase(it);
        }

        for (const ParticleEffectEmitter& emitter : asset.emitters)
        {
            if (!emitter.descriptor.enabled || !emitter.compiledProgram.valid)
            {
                const auto found = emitterEntities.find(emitter.stableId);
                if (found != emitterEntities.end())
                {
                    if (entityAlive(found->second))
                        world.destroyEntity(found->second);
                    emitterEntities.erase(found);
                }
                continue;
            }

            ParticleEmitterComponent descriptor = gts::particles::compiledParticleRuntimeDescriptor(emitter);
            descriptor.effectPath               = path;
            descriptor.effectEmitterId          = emitter.stableId;
            descriptor.reloadFromEffect         = false;
            if (descriptor.randomSeed == 0u)
                descriptor.randomSeed = 1u;

            Entity     entity = INVALID_ENTITY;
            const auto found  = emitterEntities.find(emitter.stableId);
            if (found != emitterEntities.end() && entityAlive(found->second))
                entity = found->second;
            else
            {
                entity = world.createEntity();
                world.addComponent(entity, TransformComponent{});
                emitterEntities[emitter.stableId] = entity;
            }
            if (!world.hasComponent<ParticleEmitterComponent>(entity))
                world.addComponent(entity, descriptor);
            else
                world.getComponent<ParticleEmitterComponent>(entity) = descriptor;

            TransformComponent& transform = ensureTransform(entity);
            transform.position            = {0.0f, 0.0f, 0.0f};
            transform.rotation            = {0.0f, 0.0f, 0.0f};
            transform.scale               = {1.0f, 1.0f, 1.0f};
            gts::transform::markDirty(world, entity);

            if (!world.hasComponent<ParticleEmitterRuntimeComponent>(entity))
            {
                ParticleEmitterRuntimeComponent runtime;
                runtime.rngState = descriptor.randomSeed == 0u ? entity.id + 1u : descriptor.randomSeed;
                runtime.particles.reserve(std::max(1u, descriptor.maxParticles));
                world.addComponent(entity, runtime);
            }
            auto& runtime             = world.getComponent<ParticleEmitterRuntimeComponent>(entity);
            runtime.playbackTimeScale = playbackTimeScale;
            runtime.playbackPaused    = playbackPaused;
            if (runtime.particles.capacity() < descriptor.maxParticles)
                runtime.particles.reserve(std::max(1u, descriptor.maxParticles));
        }
    }

    void ParticlePreviewWorld::resetSimulation()
    {
        world.forEach<ParticleEmitterRuntimeComponent>(
            [](Entity, ParticleEmitterRuntimeComponent& runtime)
            {
                runtime.particles.clear();
                runtime.spawnAccumulator = 0.0f;
                runtime.emitterAge       = 0.0f;
                runtime.burstRepeatCounts.clear();
                runtime.textureID = 0;
                runtime.meshID    = 0;
                runtime.boundTexturePath.clear();
                runtime.boundMeshPath.clear();
            });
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

        if (cameraEntity == INVALID_ENTITY || !entityAlive(cameraEntity))
            createCamera();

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

        TransformComponent& transform = ensureTransform(cameraEntity);
        transform.position            = orbitCameraPosition(cameraState);
        gts::transform::markDirty(world, cameraEntity);

        CameraDescriptionComponent& camera = world.getComponent<CameraDescriptionComponent>(cameraEntity);
        camera.target                      = cameraState.target;
        camera.up                          = {0.0f, 1.0f, 0.0f};
        camera.aspectRatio        = static_cast<float>(std::max(1u, width)) / static_cast<float>(std::max(1u, height));
        camera.active             = true;
        const bool playbackPaused = !playing;
        world.forEach<ParticleEmitterRuntimeComponent>(
            [&](Entity, ParticleEmitterRuntimeComponent& runtime)
            {
                runtime.playbackTimeScale = playbackTimeScale;
                runtime.playbackPaused    = playbackPaused;
            });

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

    TransformComponent& ParticlePreviewWorld::ensureTransform(Entity entity)
    {
        if (!world.hasComponent<TransformComponent>(entity))
            world.addComponent(entity, TransformComponent{});
        return world.getComponent<TransformComponent>(entity);
    }

    bool ParticlePreviewWorld::entityAlive(Entity entity) const
    {
        return entity != INVALID_ENTITY && world.hasComponent<TransformComponent>(entity);
    }
} // namespace gts::tools
