#include "EngineToolStateComponent.h"
#include "BoundsComponent.h"
#include "TransformHierarchyHelpers.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolWorkspaceComponent.h"
#include "EngineGizmoStateComponent.h"
#include "EngineToolSelectionHighlightSystem.h"
#include "DebugDrawSettingsComponent.h"
#include "ToolPane.h"
#include "WorldMarkers.h"
#include "ToolPreviewSceneSetup.h"
#include "AssetColliders.h"
#include "AssetPreviewWorld.h"
#include "AssetBrowserSession.h"
#include "ParticleFrameData.h"
#include "RendererParticleSceneFeature.h"

#include "RenderingControllerContext.h"
#include <algorithm>
#include <array>
#include <utility>
#include <cmath>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "AssetManifest.h"
#include "VisualAsset.h"
#include "GtsModels.h"
#include "CameraDescriptionComponent.h"
#include "ColliderShape.h"
#include "ClothComponent.h"
#include "DebugDrawBatchPrimitives.h"
#include "DebugDrawSystem.h"
#include "DirectionalLightComponent.h"
#include "DynamicMeshComponent.h"
#include "MaterialAssetRealization.h"
#include "MaterialRuntime.h"
#include "StaticMeshComponent.h"
#include <numbers>
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EditorPreviewRenderData.h"
#include "EngineToolViewportCameraControl.h"
#include "GlmConfig.h"
#include "MaterialReferenceHelpers.h"
#include "ModelInstanceComponent.h"
#include "PointLightComponent.h"
#include "RenderPipeline.h"
#include "TimeContext.h"
#include "TransformComponent.h"
#include "TransformDirtyHelpers.h"
#include "TransformWorldResolver.h"
#include "GtsStaticVertex.h"

namespace gts::tools
{
    namespace
    {
        void requirePlayback(const GtsModelInstanceStatus& status)
        {
            if (!status.succeeded())
                throw std::runtime_error("Asset animation: " + status.diagnostics.front().message);
        }
    } // namespace

    struct AssetPreviewWorld::FramedBounds
    {
        glm::vec3 offset{0.0f};
        glm::vec3 center = {0.0f, 0.5f, 0.0f};
        float     radius = 0.75f;
    };
    AssetPreviewWorld::AssetPreviewWorld(const ToolPreviewInputs& preview) : inputs(preview) {}

    AssetPreviewWorld::~AssetPreviewWorld() = default;

    void AssetPreviewWorld::ensure(const EcsControllerContext& context)
    {
        if (installed || !inputs.renderer.resources)
            return;

        // Consume this frame's lines before transform and geometry preparation.
        world.addControllerSystem<debugdraw::DebugDrawSystem>(inputs.execution.preparation);
        modelInstances(world, context);
        installPreviewScene(world, inputs);
        gts::rendering::installRendererParticleSceneFeature(world, inputs.execution);
        installed = true;

        world.createSingleton<EngineToolStateComponent>().visible = true;
        world.createSingleton<EngineToolInputCaptureComponent>();
        world.createSingleton<EngineToolWorkspaceComponent>();
        world.createSingleton<EngineGizmoStateComponent>();
        debugdraw::ensureSettings(world);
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
                appendPreviewGridLine(
                    mesh.vertices, mesh.indices, {-extent, 0.0f, p}, {extent, 0.0f, p}, thickness, color);
                appendPreviewGridLine(
                    mesh.vertices, mesh.indices, {p, 0.0f, -extent}, {p, 0.0f, extent}, thickness, color);
            }

            gts::rendering::SurfaceMaterialDescriptor material;
            material.baseColor       = {1.0f, 1.0f, 1.0f, 0.72f};
            material.shaderFamily    = MaterialShaderFamily::Unlit;
            material.vertexColorOnly = true;
            material.doubleSided     = true;
            material.depthWrite      = true;

            world.addComponent(gridEntity, TransformComponent{});
            world.addComponent(gridEntity, mesh);
            world.addComponent(gridEntity, gts::rendering::sharedSurfaceMaterialReference(world, material));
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
        clearAsset();
        cameraEntity = INVALID_ENTITY;
        world.clear();
        renderPipeline.resetSceneState();
        installed = false;
    }

    void AssetPreviewWorld::clearAsset()
    {
        if (assetEntity == INVALID_ENTITY)
            return;

        playing       = false;
        selectedClip  = 0;
        animatedModel = nullptr;
        clips.clear();
        clothSelection = 0;
        clothView      = ClothView::Isolate;
        clothShift     = 0;
        clothPositions.clear();
        clothTargets.clear();
        clothDirty = false;
        if (staging)
            stage.leaveWorld(world);
        if (entityAlive(assetEntity))
            world.destroyEntity(assetEntity);
        assetEntity = INVALID_ENTITY;
        if (surfaceHandle.valid())
        {
            rendering::materialRuntime(world).destroyInstance(surfaceHandle);
            surfaceHandle = {};
            previewSurface.reset();
        }
        currentManifestPath.clear();
        if (staging)
        {
            stage   = WorldEditorSession{};
            picker  = EngineToolWorldPickerSystem{};
            staging = false;
        }
        currentManifest = {};
        parts.clear();
        styles.clear();
        variantName.clear();
        colorPreview.reset();
        previewColliders.clear();
        colliderGuides = {};
    }

    bool AssetPreviewWorld::matches(const std::string& manifestPath, const assets::AssetManifest& manifest) const
    {
        // Only visual inputs recreate the preview. Collider drafts and saves leave playback and orbit intact.
        return manifestPath == currentManifestPath && manifest.id == currentManifest.id &&
               manifest.sourceModelPath == currentManifest.sourceModelPath &&
               manifest.collisionNode == currentManifest.collisionNode && manifest.cloth == currentManifest.cloth &&
               manifest.baseColorTexturePath == currentManifest.baseColorTexturePath &&
               manifest.materialMode == currentManifest.materialMode && manifest.scale == currentManifest.scale &&
               manifest.bounds == currentManifest.bounds && manifest.preview == currentManifest.preview &&
               manifest.baseAtGround == currentManifest.baseAtGround;
    }

    void AssetPreviewWorld::updateStage(const EcsControllerContext&            ctx,
                                        AssetDocument&                         entry,
                                        const EngineToolInputCaptureComponent& capture,
                                        ToolShellView&                         view,
                                        const AssetDocument*                   dragging,
                                        std::span<const ToolCommand>           commands)
    {
        EcsControllerContext preview{.world = world, .input = ctx.input, .time = ctx.time, .frameData = ctx.frameData};
        rendering::controllerContext(preview).resources       = inputs.renderer.resources;
        auto& state                                           = world.getSingleton<EngineToolStateComponent>();
        auto& workspace                                       = world.getSingleton<EngineToolWorkspaceComponent>();
        workspace                                             = ctx.world.getSingleton<EngineToolWorkspaceComponent>();
        workspace.isolated                                    = true;
        world.getSingleton<EngineToolInputCaptureComponent>() = capture;
        auto& settings                                        = debugdraw::ensureSettings(world);
        settings.enabled                                      = view.debugGuidesAvailable;
        settings.overlays                                     = view.overlays;
        if (!staging || entry.composition != stage.currentDocument() || entry.composition->refreshPreview)
        {
            clearAsset();
            state                                           = {};
            state.visible                                   = true;
            world.getSingleton<EngineGizmoStateComponent>() = {};
            if (ctx.world.hasAny<EngineGizmoStateComponent>())
                world.getSingleton<EngineGizmoStateComponent>().enabled =
                    ctx.world.getSingleton<EngineGizmoStateComponent>().enabled;
            currentManifest.bounds = entry.prefabBounds;
            stage.mount(preview, state, entry.composition, false);
            entry.composition->refreshPreview = false;
            assetEntity                       = state.editingRoot;
            staging                           = true;
        }
        stage.markerCatalog = view.markerCatalog;
        stage.syncScene(world, state);
        for (const auto& command : commands)
        {
            stage.finishStroke(world);
            if (command.type == ToolCommandType::FrameSelection)
            {
                auto&      camera   = entry.composition->camera;
                const auto selected = state.selectedEntity;
                if (selected == assetEntity || !world.hasComponent<TransformComponent>(selected))
                    camera = {};
                else
                {
                    const auto matrix = transform::resolvedWorldMatrix(world, selected);
                    camera.target     = glm::vec3(matrix[3]);
                    camera.distance   = 2;
                    if (world.hasComponent<BoundsComponent>(selected))
                    {
                        const auto& bounds = world.getComponent<BoundsComponent>(selected);
                        camera.target      = glm::vec3(matrix * glm::vec4((bounds.min + bounds.max) * .5f, 1));
                        camera.distance =
                            std::max(.25f, 1.3f * glm::length(glm::mat3(matrix) * (bounds.max - bounds.min)));
                    }
                }
            }
            else
                stage.execute(preview, command, state);
        }
        stage.syncScene(world, state);
        assetEntity       = state.editingRoot;
        entry.composition = stage.currentDocument();
        stage.updateAssetDrag(preview, state, dragging, capture.primaryReleased, view.draggingMarker);
        if (!dragging)
        {
            stage.updatePlacement(preview, state);
            stage.updateBrush(world, state);
        }
        gizmos.update(preview);
        picker.update(preview);
        EngineToolSelectionHighlightSystem{}.update(preview);
        stage.updateView(preview, state, view);
        view.status  = state.status;
        view.markers = projectWorldMarkers(preview, view.overlays, state.selectedEntity);
    }

    void AssetPreviewWorld::syncSurface(const EcsControllerContext& context, const AssetDocument& doc)
    {
        const auto& value = doc.currentSurface();
        const auto  shape = doc.previewShape;
        const auto  key   = doc.manifestPath + "#" + std::to_string(shape);
        if (currentManifestPath == key && previewSurface == value)
            return;
        const auto asset       = value.cook(doc.catalog->resources());
        auto&      runtime     = rendering::materialRuntime(world);
        const auto description = rendering::MaterialAssetRealization::makeInstance(
            asset, runtime.surfaceDefinition(asset.shaderFamily), "resources/materials");
        if (currentManifestPath != key)
        {
            if (shape >= 3)
            {
                auto manifest        = doc.catalog->model(doc.previewModels.at(shape - 3));
                manifest.appearances = {};
                syncAsset(context, key, manifest);
            }
            else
            {
                clearAsset();
                DynamicMeshComponent mesh;
                mesh.sourceAttributes = StandardVertexAttributes;
                const glm::vec3 center{0, .56f, 0};
                const auto      grid = [&](uint32_t nx, uint32_t ny, const auto& evaluate)
                {
                    for (uint32_t y = 0; y <= ny; ++y)
                        for (uint32_t x = 0; x <= nx; ++x)
                        {
                            const auto      index = static_cast<uint32_t>(mesh.vertices.size());
                            const glm::vec2 uv{float(x) / nx, float(y) / ny};
                            auto            vertex = evaluate(uv);
                            vertex.texCoord        = uv;
                            mesh.vertices.push_back(vertex);
                            if (x < nx && y < ny)
                            {
                                const auto next = index + nx + 1;
                                mesh.indices.insert(mesh.indices.end(),
                                                    {index, index + 1, next, next, index + 1, next + 1});
                            }
                        }
                };
                if (shape == 0)
                    grid(48,
                         24,
                         [&](glm::vec2 uv)
                         {
                             const float     theta = uv.x * 2 * std::numbers::pi_v<float>,
                                             phi   = (uv.y - .5f) * std::numbers::pi_v<float>;
                             const glm::vec3 n{
                                 std::sin(theta) * std::cos(phi), std::sin(phi), std::cos(theta) * std::cos(phi)};
                             return GtsStaticVertex{.pos     = center + n * .55f,
                                                    .normal  = n,
                                                    .tangent = {std::cos(theta), 0, -std::sin(theta), 1}};
                         });
                else
                {
                    for (glm::vec3 n : std::array<glm::vec3, 6>{
                             {{0, 0, 1}, {0, 0, -1}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}}})
                    {
                        const glm::vec3 t = n.y ? glm::vec3(1, 0, 0) : glm::cross(glm::vec3(0, 1, 0), n);
                        grid(1,
                             1,
                             [&](glm::vec2 uv)
                             {
                                 return GtsStaticVertex{.pos     = center + (shape == 1 ? 0.f : .5f) * n +
                                                                   (uv.x - .5f) * t + (uv.y - .5f) * glm::cross(n, t),
                                                        .normal  = n,
                                                        .tangent = glm::vec4(t, 1)};
                             });
                        if (shape == 1)
                            break;
                    }
                }
                assetEntity = world.createEntity();
                world.addComponent(assetEntity, TransformComponent{});
                world.addComponent(assetEntity, std::move(mesh));
                currentManifest.bounds.min = {-.55f, 0, -.55f};
                currentManifest.bounds.max = {.55f, 1.12f, .55f};
                currentManifestPath        = key;
            }
        }
        if (!surfaceHandle.valid())
        {
            surfaceHandle = runtime.createInstance(description);
            if (animatedModel)
            {
                requirePlayback(animatedModel->setMaterialOverride(surfaceHandle, runtime.lifetimeToken()));
            }
            else
            {
                if (world.hasComponent<StaticMeshComponent>(assetEntity))
                    world.getComponent<StaticMeshComponent>(assetEntity).useMeshMaterials = false;
                if (world.hasComponent<MaterialReferenceComponent>(assetEntity))
                    world.getComponent<MaterialReferenceComponent>(assetEntity).material = surfaceHandle;
                else
                    world.addComponent(assetEntity, MaterialReferenceComponent{surfaceHandle});
            }
        }
        else
            runtime.setInstance(surfaceHandle, description);
        previewSurface = value;
    }
    void AssetPreviewWorld::syncAsset(const EcsControllerContext&  context,
                                      const std::string&           manifestPath,
                                      const assets::AssetManifest& manifest)
    {
        if (!installed || matches(manifestPath, manifest))
            return;

        const rendering::VisualAsset asset(context, manifest);
        clearAsset();
        TransformComponent transform;
        transform.scale     = manifest.scale;
        transform.position  = framedBounds(manifest).offset;
        assetEntity         = asset.instantiate(world, transform);
        parts               = rendering::visualParts(world, assetEntity);
        currentManifest     = manifest;
        currentManifestPath = manifestPath;

        if (!world.hasComponent<ModelInstanceComponent>(assetEntity))
            return;

        const auto instance = world.getComponent<ModelInstanceComponent>(assetEntity).instance;
        animatedModel       = instance.get();
        if (!manifest.cloth.empty() || !instance->clothGarments().empty())
        {
            const auto pattern = physics::prepareCloth(instance->model(), manifest.cloth);
            world.addComponent(assetEntity, physics::ClothComponent(pattern));
            // The preview root stays fixed while the camera orbits.
            gts::transform::TransformWorldResolver{}.resolve(world);
        }
        const auto available = listGtsModelClips(instance->model());
        for (const auto& clip : available)
        {
            std::string label = clip.name;
            if (label.empty())
                label = "Clip " + std::to_string(clip.reference.index());
            else if (std::ranges::count(available, label, &GtsModelClipInfo::name) > 1)
                label += " [" + std::to_string(clip.reference.index()) + "]";
            for (const auto use : clip.compatibleUses)
            {
                auto& choice = clips.emplace_back(nextClipId++, label, clip.reference, use);
                if (clip.compatibleUses.size() > 1)
                    choice.name += " / hierarchy " + std::to_string(use);
            }
        }
        if (clips.empty())
            return;
        selectClip(clips.front().id);
    }

    void AssetPreviewWorld::syncAppearance(const assets::AssetAppearances&            appearances,
                                           const std::string&                         variant,
                                           std::optional<assets::MaterialColorSource> preview)
    {
        if (parts.empty() || (!styles.empty() && currentManifest.appearances == appearances && variantName == variant &&
                              colorPreview == preview))
            return;
        styles = rendering::setVisualAppearance(world, assetEntity, parts, appearances, variant, preview);
        currentManifest.appearances = appearances;
        variantName                 = variant;
        colorPreview                = preview;
        clothDirty                  = true;
    }

    AssetPreviewPlayback AssetPreviewWorld::playback() const
    {
        AssetPreviewPlayback result;
        if (!clips.empty())
        {
            const auto& clip  = clips[selectedClip];
            const auto& state = animatedModel->animationOccurrences()[clip.use].playback();
            result = {clips, clip.id, state.timeSeconds, clip.reference.durationSeconds(), playing, state.reverse};
        }
        result.parts      = parts;
        result.styles     = styles;
        result.clothView  = clothView;
        result.clothShift = clothShift;
        if (clothSelection)
        {
            const auto& cloth = animatedModel->clothGarments()[clothSelection - 1];
            const auto& simulation =
                world.getComponent<physics::ClothComponent>(assetEntity).garments()[clothSelection - 1];
            result.clothSettings  = simulation.settings;
            result.clothStepMs    = simulation.stepMilliseconds;
            result.clothSelection = clothSelection;
            result.particles      = cloth.particles.size();
            result.triangles      = cloth.triangles.size();
        }
        return result;
    }

    void AssetPreviewWorld::showCloth(uint32_t selection, ClothView view, float shift)
    {
        if (!animatedModel || selection > animatedModel->clothGarments().size())
            return;
        clothView = view;
        if (clothSelection == selection)
        {
            clothDirty = clothDirty || clothShift != shift;
            clothShift = shift;
            return;
        }

        if (clothSelection && clothShift != 0)
            animatedModel->clearClothSurface(clothSelection - 1);
        clothSelection = selection;
        clothDirty     = true;
        clothShift     = 0;
        if (selection)
            clothTargets.resize(animatedModel->clothGarments()[selection - 1].particles.size());
    }

    void AssetPreviewWorld::tuneCloth(const assets::ClothSettings& settings, bool reset)
    {
        auto& state    = world.getComponent<physics::ClothComponent>(assetEntity).garments()[clothSelection - 1];
        state.settings = settings;
        state.reset    = state.reset || reset;
        clothShift     = 0;
        clothDirty     = true;
    }

    void AssetPreviewWorld::selectClip(uint32_t id)
    {
        const auto choice = std::ranges::find(clips, id, &AssetPreviewClip::id);
        if (choice == clips.end())
            return;

        const auto previousUse = clips[selectedClip].use;
        if (previousUse != choice->use)
            requirePlayback(animatedModel->stop(previousUse));
        requirePlayback(animatedModel->play(choice->use, choice->reference, {.restart = true}));
        selectedClip = static_cast<std::size_t>(choice - clips.begin());
        clothDirty   = true;
        playing      = false;
    }

    void AssetPreviewWorld::togglePlayback(bool reverse)
    {
        if (clips.empty() || clips[selectedClip].reference.durationSeconds() == 0)
            return;

        const auto& clip  = clips[selectedClip];
        const auto& state = animatedModel->animationOccurrences()[clip.use].playback();
        if (playing && state.reverse == reverse)
        {
            playing = false;
            return;
        }

        if (state.reverse != reverse)
        {
            // Changing direction starts a new traversal. Preserve an interior pose.
            const double time = state.timeSeconds;
            requirePlayback(animatedModel->play(clip.use, clip.reference, {.reverse = reverse}));
            if (time > 0 && time < clip.reference.durationSeconds())
                requirePlayback(animatedModel->seek(clip.use, time));
        }
        playing = true;
    }

    void AssetPreviewWorld::stepSample(bool reverse)
    {
        if (clips.empty())
            return;
        requirePlayback(animatedModel->stepSample(clips[selectedClip].use, reverse));
        clothDirty = true;
        playing    = false;
    }

    void AssetPreviewWorld::seek(double timeSeconds)
    {
        if (clips.empty())
            return;
        requirePlayback(animatedModel->seek(clips[selectedClip].use, timeSeconds));
        clothDirty = true;
        playing    = false;
    }

    EditorPreviewRenderData AssetPreviewWorld::buildFrame(EngineToolOrbitCameraState&             cameraState,
                                                          float                                   dt,
                                                          const RenderViewportRect&               viewport,
                                                          std::span<const physics::ColliderShape> colliders,
                                                          uint32_t                                colliderHighlight,
                                                          JobSystem*                              jobs,
                                                          const EngineToolInputCaptureComponent&  inputCapture)
    {
        if (!installed || !entityAlive(assetEntity))
            return {};

        if (!entityAlive(cameraEntity))
            createCamera();

        auto bounds = framedBounds(currentManifest);
        if (staging)
        {
            bounds.center -= bounds.offset;
            bounds.radius = std::max(1.25f, bounds.radius);
        }
        const float     distance      = std::max(currentManifest.preview.cameraDistance, bounds.radius * 2.35f + 0.35f);
        const glm::vec3 viewDirection = glm::normalize(glm::vec3(0.88f, 0.42f, 1.08f));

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
            cameraState.minDistance = staging ? .08f : std::max(0.08f, bounds.radius * .28f);
            cameraState.maxDistance = std::max(20.0f, bounds.radius * 12.0f + 4.0f);
            cameraState.distance = glm::clamp(cameraState.distance, cameraState.minDistance, cameraState.maxDistance);
        }

        applyOrbitCameraInput(cameraState, inputCapture, !staging);

        gts::transform::setLocalPosition(world, cameraEntity, orbitCameraPosition(cameraState));

        CameraDescriptionComponent& camera = world.getComponent<CameraDescriptionComponent>(cameraEntity);
        camera.target                      = cameraState.target;
        camera.up                          = {0.0f, 1.0f, 0.0f};
        camera.fov                         = glm::radians(54.0f);
        camera.nearClip                    = std::max(0.01f, cameraState.distance - bounds.radius * 4.0f);
        camera.farClip                     = std::max(30.0f, cameraState.distance + bounds.radius * 5.0f);
        camera.active                      = true;

        TimeContext previewTime;
        previewTime.unscaledDeltaTime = std::clamp(dt, 0.0f, 0.1f);
        previewTime.deltaTime         = previewTime.unscaledDeltaTime;
        previewTime.timeScale         = 1.0f;
        previewTime.frame             = ++frame;

        if (playing)
            requirePlayback(animatedModel->updateAnimations(previewTime.deltaTime));

        EcsControllerContext previewCtx{.world = world, .frameData = {}};
        auto&                rendering               = gts::rendering::controllerContext(previewCtx);
        rendering.resources                          = inputs.renderer.resources;
        previewCtx.frameData.edit<gts::JobSystem*>() = jobs;
        previewCtx.time                              = &previewTime;
        rendering.window                             = viewport;
        rendering.sceneViewport                      = rendering.window;

        if (playing || clothDirty)
            physics::advanceCloth(world, playing ? std::max(dt, 0.0f) : 0.0f, jobs);

        const bool inspectCloth = clothSelection && animatedModel->garmentVisible(clothSelection - 1);
        if (inspectCloth && (playing || clothDirty))
        {
            const auto  garment = clothSelection - 1;
            const auto& state   = world.getComponent<physics::ClothComponent>(assetEntity).garments()[garment];
            if (state.settings.enabled)
                clothPositions.assign(state.positions().begin(), state.positions().end());
            else
            {
                const auto& cloth = animatedModel->clothGarments()[garment];
                animatedModel->sampleClothTargets(garment, clothTargets);
                clothPositions = clothTargets;
                for (size_t i = 0; i < clothPositions.size(); ++i)
                    clothPositions[i].x += clothShift * (1.0f - cloth.particles[i].pin);
                animatedModel->setClothSurface(garment, clothTargets, clothPositions);
            }

            const auto placement = world.getComponent<TransformComponent>(assetEntity).getModelMatrix();
            for (auto& point : clothPositions)
                point = glm::vec3(placement * glm::vec4(point, 1));
        }
        clothDirty = false;

        if (inspectCloth && clothView != ClothView::Garment)
        {
            using debugdraw::DebugDrawColor;
            constexpr std::array colors{DebugDrawColor::Blue,
                                        DebugDrawColor::Cyan,
                                        DebugDrawColor::Green,
                                        DebugDrawColor::Yellow,
                                        DebugDrawColor::Orange,
                                        DebugDrawColor::Red};
            const auto&          cloth = animatedModel->clothGarments()[clothSelection - 1];
            const auto edges = world.getComponent<physics::ClothComponent>(assetEntity).edges(clothSelection - 1);
            auto&      queue = debugdraw::ensureQueue(world);
            for (const auto& edge : edges)
            {
                const auto midpoint = (clothPositions[edge.first] + clothPositions[edge.second]) * 0.5f;
                for (const auto point : {edge.first, edge.second})
                {
                    const auto color =
                        static_cast<size_t>(std::round(cloth.particles[point].pin * (colors.size() - 1)));
                    debugdraw::line(queue, clothPositions[point], midpoint, colors[color], bounds.radius * 0.003f);
                }
            }
        }

        if (!colliders.empty())
        {
            const auto placement = world.getComponent<TransformComponent>(assetEntity).getModelMatrix();
            if (!currentManifest.collisionNode.empty())
            {
                if (previewColliders.empty() || !std::ranges::equal(currentManifest.colliders, colliders))
                {
                    currentManifest.colliders.assign(colliders.begin(), colliders.end());
                    previewColliders = assets::resolveAssetColliders(world, currentManifest, currentManifest.colliders);
                }
                colliders = previewColliders;
            }
            colliderGuides.draw(debugdraw::ensureQueue(world),
                                colliders,
                                placement,
                                bounds.radius * 0.012f,
                                colliderHighlight,
                                {true, true});
        }

        colliderGuides.finishFrame();
        world.updateControllers(previewCtx);

        auto data = extractPreview(world, renderPipeline, viewport);
        if (staging)
            data.particleData = gts::rendering::particleFrame(world);
        if (!inspectCloth || clothView != ClothView::Isolate)
            data.modelFrame = renderPipeline.extractModels(world, inputs.renderer.resources);
        return data;
    }

    void AssetPreviewWorld::createCamera()
    {
        cameraEntity = world.createEntity();

        TransformComponent transform;
        transform.position = {1.8f, 1.25f, 2.4f};

        CameraDescriptionComponent camera;
        camera.target              = {0.0f, 0.55f, 0.0f};
        camera.up                  = {0.0f, 1.0f, 0.0f};
        camera.fov                 = glm::radians(54.0f);
        camera.nearClip            = 0.03f;
        camera.farClip             = 120.0f;
        camera.matchViewportAspect = true;
        camera.active              = true;

        world.addComponent(cameraEntity, transform);
        world.addComponent(cameraEntity, camera);
    }

    AssetPreviewWorld::FramedBounds AssetPreviewWorld::framedBounds(const assets::AssetManifest& manifest)
    {
        const glm::vec3 scaledMin =
            glm::min(manifest.bounds.min * manifest.scale, manifest.bounds.max * manifest.scale);
        const glm::vec3 scaledMax =
            glm::max(manifest.bounds.min * manifest.scale, manifest.bounds.max * manifest.scale);
        const glm::vec3 center = (scaledMin + scaledMax) * 0.5f;

        FramedBounds bounds;
        bounds.offset = {-center.x, -scaledMin.y, -center.z};
        bounds.center = center + bounds.offset;

        const glm::vec3 size = glm::max(scaledMax - scaledMin, glm::vec3(0.10f, 0.10f, 0.10f));
        bounds.radius        = std::max(0.35f, glm::length(size) * 0.5f);
        return bounds;
    }

    bool AssetPreviewWorld::entityAlive(Entity entity) const
    {
        return entity != INVALID_ENTITY && world.hasComponent<TransformComponent>(entity);
    }
} // namespace gts::tools
