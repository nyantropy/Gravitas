#include "EngineToolSelectionHelpers.h"
#include "EngineToolCameraSystem.h"
#include "RenderingControllerContext.h"
#include <cmath>
#include <limits>
#include "GlmConfig.h"
#include "ActiveCameraViewStateComponent.h"
#include "CameraControlOverrideComponent.h"
#include "CameraDescriptionComponent.h"
#include "CameraGpuComponent.h"
#include "CameraOverrideComponent.h"
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "EngineToolCameraStateComponent.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolPreviewCameraComponent.h"
#include "EngineToolStateComponent.h"
#include "EngineToolViewportCameraControl.h"
#include "RenderCameraSelectionComponent.h"
#include "RenderViewportComponent.h"
#include "ToolEntityLabelComponent.h"
#include "TransformComponent.h"
#include "TransformDirtyHelpers.h"
#include "TransformHierarchyHelpers.h"
#include "TransformMatrixHelpers.h"
#include "WorldTransformComponent.h"

namespace gts::tools
{

    Entity EngineToolCameraSystem::createToolCameraEntity(ECSWorld& world, float aspectRatio)
    {
        Entity entity = world.createEntity();

        CameraDescriptionComponent camera;
        camera.active      = false;
        camera.fov         = glm::radians(70.0f);
        camera.aspectRatio = aspectRatio;
        camera.nearClip    = 0.05f;
        camera.farClip     = 500.0f;
        camera.target      = {0.0f, 0.0f, -1.0f};

        ToolEntityLabelComponent label;
        label.name       = "Tool Camera";
        label.category   = "Tools";
        label.selectable = false;

        world.addComponent(entity, TransformComponent{});
        world.addComponent(entity, camera);
        world.addComponent(entity, CameraControlOverrideComponent{});
        world.addComponent(entity, CameraOverrideComponent{});
        world.addComponent(entity, label);
        return entity;
    }

    void EngineToolCameraSystem::ensureToolCameraState(ECSWorld& world, float aspectRatio)
    {
        if (world.hasAny<EngineToolCameraStateComponent>())
        {
            EngineToolCameraStateComponent& state = world.getSingleton<EngineToolCameraStateComponent>();
            if (isValidCameraEntity(world, state.toolCameraEntity))
                return;

            state.toolCameraEntity     = createToolCameraEntity(world, aspectRatio);
            state.active               = false;
            state.previousActiveCamera = invalidToolEntity();
            return;
        }

        EngineToolCameraStateComponent& state = world.createSingleton<EngineToolCameraStateComponent>();
        state.toolCameraEntity                = createToolCameraEntity(world, aspectRatio);
    }

    void EngineToolCameraSystem::update(const EcsControllerContext& ctx)
    {
        float activeAspect = 0.0f;
        if (ctx.world.hasAny<RenderViewportComponent>())
        {
            const auto& viewport = ctx.world.getSingleton<RenderViewportComponent>();
            if (viewport.sceneViewport.valid())
                activeAspect = viewport.sceneViewport.aspect();
        }
        if (activeAspect <= 0.0f)
        {
            const float windowAspect = gts::rendering::controllerContext(ctx).windowAspectRatio;
            activeAspect             = windowAspect > 0.0f ? windowAspect : 1.0f;
        }
        const bool toolsVisible =
            ctx.world.hasAny<EngineToolStateComponent>() && ctx.world.getSingleton<EngineToolStateComponent>().visible;

        if (!toolsVisible)
        {
            clearPreferredRenderCamera(ctx.world);
            if (ctx.world.hasAny<EngineToolCameraStateComponent>())
            {
                EngineToolCameraStateComponent& cameraState = ctx.world.getSingleton<EngineToolCameraStateComponent>();
                if (cameraState.active)
                    deactivate(ctx, cameraState, activeAspect);
            }
            return;
        }

        ensureToolCameraState(ctx.world, activeAspect);
        EngineToolCameraStateComponent& cameraState = ctx.world.getSingleton<EngineToolCameraStateComponent>();

        if (!cameraState.active)
            activate(ctx, cameraState, activeAspect);

        updateActiveToolCamera(ctx, cameraState, activeAspect);
    }

    bool EngineToolCameraSystem::isValidCameraEntity(ECSWorld& world, Entity entity)
    {
        return entity.id != std::numeric_limits<EntityId>::max() && world.hasComponent<TransformComponent>(entity) &&
               world.hasComponent<CameraDescriptionComponent>(entity);
    }

    glm::vec3 EngineToolCameraSystem::safeForward(const glm::vec3& value)
    {
        if (glm::dot(value, value) <= 0.000001f)
            return {0.0f, 0.0f, -1.0f};
        return glm::normalize(value);
    }

    glm::vec3 EngineToolCameraSystem::worldCameraPosition(ECSWorld& world, Entity entity)
    {
        if (world.hasComponent<TransformComponent>(entity) || world.hasComponent<WorldTransformComponent>(entity))
        {
            return gts::transform::worldPositionFromMatrix(gts::transform::resolvedWorldMatrix(world, entity));
        }

        return glm::vec3(0.0f);
    }

    void EngineToolCameraSystem::setCameraActive(ECSWorld& world, Entity entity, bool active, float aspectRatio)
    {
        if (entity.id == invalidToolEntity().id || !world.hasComponent<CameraDescriptionComponent>(entity))
        {
            return;
        }

        CameraDescriptionComponent& camera = world.getComponent<CameraDescriptionComponent>(entity);
        camera.active                      = active;
        camera.aspectRatio                 = aspectRatio;

        if (world.hasComponent<CameraGpuComponent>(entity))
        {
            CameraGpuComponent& gpu = world.getComponent<CameraGpuComponent>(entity);
            gpu.active              = active;
            gpu.dirty               = true;

            if (active && !world.hasComponent<CameraOverrideComponent>(entity))
            {

                const glm::vec3 position = worldCameraPosition(world, entity);
                gpu.viewMatrix           = glm::lookAt(position, camera.target, camera.up);
                gpu.projMatrix = glm::perspective(camera.fov, camera.aspectRatio, camera.nearClip, camera.farClip);
                gpu.projMatrix[1][1] *= -1.0f;
            }
        }
    }

    void EngineToolCameraSystem::syncActiveCameraView(ECSWorld&        world,
                                                      Entity           entity,
                                                      const glm::mat4& view,
                                                      const glm::mat4& proj)
    {
        ActiveCameraViewStateComponent* state = nullptr;
        if (world.hasAny<ActiveCameraViewStateComponent>())
            state = &world.getSingleton<ActiveCameraViewStateComponent>();
        else
            state = &world.createSingleton<ActiveCameraViewStateComponent>();

        state->activeCamera   = entity;
        state->viewMatrix     = view;
        state->projMatrix     = proj;
        state->viewProjMatrix = proj * view;
        state->valid          = entity.id != invalidToolEntity().id;
    }

    void EngineToolCameraSystem::setPreferredRenderCamera(ECSWorld& world, Entity entity)
    {
        RenderCameraSelectionComponent* selection = nullptr;
        if (world.hasAny<RenderCameraSelectionComponent>())
            selection = &world.getSingleton<RenderCameraSelectionComponent>();
        else
            selection = &world.createSingleton<RenderCameraSelectionComponent>();
        selection->preferredCamera = entity;
    }

    void EngineToolCameraSystem::clearPreferredRenderCamera(ECSWorld& world)
    {
        if (!world.hasAny<RenderCameraSelectionComponent>())
            return;

        world.getSingleton<RenderCameraSelectionComponent>().preferredCamera = invalidToolEntity();
    }

    void EngineToolCameraSystem::syncActiveCameraViewFromEntity(ECSWorld& world, Entity entity)
    {
        if (entity.id == invalidToolEntity().id || !world.hasComponent<CameraDescriptionComponent>(entity))
        {
            syncActiveCameraView(world, invalidToolEntity(), glm::mat4(1.0f), glm::mat4(1.0f));
            return;
        }

        if (world.hasComponent<CameraGpuComponent>(entity))
        {
            const CameraGpuComponent& gpu = world.getComponent<CameraGpuComponent>(entity);
            syncActiveCameraView(world, entity, gpu.viewMatrix, gpu.projMatrix);
            return;
        }

        const CameraDescriptionComponent& camera   = world.getComponent<CameraDescriptionComponent>(entity);
        const glm::vec3                   position = worldCameraPosition(world, entity);
        glm::mat4                         view     = glm::lookAt(position, camera.target, camera.up);
        glm::mat4 proj = glm::perspective(camera.fov, camera.aspectRatio, camera.nearClip, camera.farClip);
        proj[1][1] *= -1.0f;
        syncActiveCameraView(world, entity, view, proj);
    }

    void EngineToolCameraSystem::activate(const EcsControllerContext&     ctx,
                                          EngineToolCameraStateComponent& state,
                                          float                           aspectRatio)
    {
        ensureToolCameraState(ctx.world, aspectRatio);

        const Entity toolCamera = state.toolCameraEntity;

        Entity currentCamera = invalidToolEntity();
        ctx.world.forEach<CameraDescriptionComponent>(
            [&](Entity entity, CameraDescriptionComponent& camera)
            {
                if (currentCamera.id != invalidToolEntity().id || entity.id == toolCamera.id || !camera.active)
                {
                    return;
                }

                currentCamera = entity;
            });

        state.previousActiveCamera = currentCamera;
        state.active               = true;
        mouseLookReady             = false;
        orbitDragActive            = false;
        panDragActive              = false;
        setPreferredRenderCamera(ctx.world, toolCamera);

        TransformComponent&         toolTransform = ctx.world.getComponent<TransformComponent>(toolCamera);
        CameraDescriptionComponent& toolDesc      = ctx.world.getComponent<CameraDescriptionComponent>(toolCamera);

        if (currentCamera.id != invalidToolEntity().id)
        {
            const CameraDescriptionComponent& sourceDesc =
                ctx.world.getComponent<CameraDescriptionComponent>(currentCamera);
            const glm::vec3 sourcePosition = worldCameraPosition(ctx.world, currentCamera);
            const glm::vec3 forward        = safeForward(sourceDesc.target - sourcePosition);

            toolTransform.position = sourcePosition;
            gts::transform::markDirty(ctx.world, toolCamera);
            toolDesc.fov      = sourceDesc.fov;
            toolDesc.nearClip = sourceDesc.nearClip;
            toolDesc.farClip  = sourceDesc.farClip;
            toolDesc.up       = sourceDesc.up;
            toolDesc.target   = sourcePosition + forward;

            yaw   = std::atan2(-forward.x, -forward.z);
            pitch = glm::clamp(std::asin(glm::clamp(forward.y, -1.0f, 1.0f)), MIN_PITCH, MAX_PITCH);
        }

        toolDesc.active      = true;
        toolDesc.aspectRatio = aspectRatio;
    }

    void EngineToolCameraSystem::deactivate(const EcsControllerContext&     ctx,
                                            EngineToolCameraStateComponent& state,
                                            float                           aspectRatio)
    {
        if (state.toolCameraEntity.id != invalidToolEntity().id &&
            ctx.world.hasComponent<CameraDescriptionComponent>(state.toolCameraEntity))
        {
            setCameraActive(ctx.world, state.toolCameraEntity, false, aspectRatio);
        }

        setCameraActive(ctx.world, state.previousActiveCamera, true, aspectRatio);
        clearPreferredRenderCamera(ctx.world);
        syncActiveCameraViewFromEntity(ctx.world, state.previousActiveCamera);
        state.active               = false;
        state.previousActiveCamera = invalidToolEntity();
        mouseLookReady             = false;
        orbitDragActive            = false;
        panDragActive              = false;
    }

    void EngineToolCameraSystem::updateActiveToolCamera(const EcsControllerContext&     ctx,
                                                        EngineToolCameraStateComponent& state,
                                                        float                           aspectRatio)
    {
        if (!isValidCameraEntity(ctx.world, state.toolCameraEntity))
            return;

        TransformComponent&         transform = ctx.world.getComponent<TransformComponent>(state.toolCameraEntity);
        CameraDescriptionComponent& camera = ctx.world.getComponent<CameraDescriptionComponent>(state.toolCameraEntity);
        const glm::vec3             previousPosition = transform.position;
        setPreferredRenderCamera(ctx.world, state.toolCameraEntity);

        if (ctx.world.hasAny<EngineToolPreviewCameraComponent>())
        {
            const EngineToolPreviewCameraComponent& preview =
                ctx.world.getSingleton<EngineToolPreviewCameraComponent>();
            if (preview.active)
            {
                applyPreviewCamera(ctx.world, state.toolCameraEntity, transform, camera, preview, aspectRatio);
                const glm::vec3 forward = safeForward(preview.target - preview.position);
                yaw                     = std::atan2(-forward.x, -forward.z);
                pitch           = glm::clamp(std::asin(glm::clamp(forward.y, -1.0f, 1.0f)), MIN_PITCH, MAX_PITCH);
                orbitDragActive = false;
                panDragActive   = false;
                return;
            }
        }

        const EngineToolInputCaptureComponent* capture = nullptr;
        if (ctx.world.hasAny<EngineToolInputCaptureComponent>())
            capture = &ctx.world.getSingleton<EngineToolInputCaptureComponent>();
        updateViewportDragState(capture);

        const float dt               = ctx.time == nullptr ? 0.0f : ctx.time->unscaledDeltaTime;
        const bool  keyboardCaptured = capture != nullptr && capture->keyboardCaptured;
        const bool  pointerViewportActive =
            capture != nullptr && (viewportAcceptsCameraInput(*capture) || orbitDragActive || panDragActive);
        const bool keyboardViewportActive = !keyboardCaptured && pointerViewportActive;
        if (ctx.input != nullptr && keyboardViewportActive)
        {
            if (ctx.input->isHeld("engine.tool_camera_yaw_left"))
                yaw += ROTATE_SPEED * dt;
            if (ctx.input->isHeld("engine.tool_camera_yaw_right"))
                yaw -= ROTATE_SPEED * dt;
            if (ctx.input->isHeld("engine.tool_camera_pitch_up"))
                pitch += ROTATE_SPEED * dt;
            if (ctx.input->isHeld("engine.tool_camera_pitch_down"))
                pitch -= ROTATE_SPEED * dt;
        }

        if (pointerViewportActive)
            updateMouseLook(capture);
        else
            mouseLookReady = false;

        pitch = glm::clamp(pitch, MIN_PITCH, MAX_PITCH);
        const glm::vec3 forward{std::cos(pitch) * -std::sin(yaw), std::sin(pitch), std::cos(pitch) * -std::cos(yaw)};
        const glm::vec3 hForward{-std::sin(yaw), 0.0f, -std::cos(yaw)};
        const glm::vec3 right = glm::normalize(glm::cross(hForward, glm::vec3(0.0f, 1.0f, 0.0f)));

        if (ctx.input != nullptr && !keyboardCaptured)
        {
            if (keyboardViewportActive && ctx.input->isHeld("engine.tool_camera_forward"))
                transform.position += forward * MOVE_SPEED * dt;
            if (keyboardViewportActive && ctx.input->isHeld("engine.tool_camera_backward"))
                transform.position -= forward * MOVE_SPEED * dt;
            if (keyboardViewportActive && ctx.input->isHeld("engine.tool_camera_left"))
                transform.position -= right * MOVE_SPEED * dt;
            if (keyboardViewportActive && ctx.input->isHeld("engine.tool_camera_right"))
                transform.position += right * MOVE_SPEED * dt;
            if (keyboardViewportActive && ctx.input->isHeld("engine.tool_camera_up"))
                transform.position.y += MOVE_SPEED * dt;
            if (keyboardViewportActive && ctx.input->isHeld("engine.tool_camera_down"))
                transform.position.y -= MOVE_SPEED * dt;
        }

        if (capture != nullptr)
        {
            if (panDragActive)
            {
                const glm::vec3 cameraUp = glm::normalize(glm::cross(right, forward));
                transform.position +=
                    (-right * capture->pointerDeltaX + cameraUp * capture->pointerDeltaY) * MOUSE_PAN_SPEED;
            }

            if (viewportAcceptsCameraInput(*capture) && std::fabs(capture->scrollY) > 0.0001f)
                transform.position += forward * (capture->scrollY * SCROLL_DOLLY_SPEED);
        }

        if (transform.position != previousPosition)
            gts::transform::markDirty(ctx.world, state.toolCameraEntity);

        camera.active      = true;
        camera.aspectRatio = aspectRatio;
        camera.target      = transform.position + forward;

        const glm::mat4 view = glm::lookAt(transform.position, camera.target, glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4       proj = glm::perspective(
            camera.fov, camera.aspectRatio > 0.0f ? camera.aspectRatio : aspectRatio, camera.nearClip, camera.farClip);
        proj[1][1] *= -1.0f;

        publishToolCameraView(ctx.world, state.toolCameraEntity, view, proj);
    }

    void EngineToolCameraSystem::applyPreviewCamera(ECSWorld&                               world,
                                                    Entity                                  entity,
                                                    TransformComponent&                     transform,
                                                    CameraDescriptionComponent&             camera,
                                                    const EngineToolPreviewCameraComponent& preview,
                                                    float                                   aspectRatio)
    {
        transform.position = preview.position;
        gts::transform::markDirty(world, entity);
        camera.active      = true;
        camera.aspectRatio = aspectRatio;
        camera.fov         = glm::radians(glm::clamp(preview.fov, 20.0f, 110.0f));
        camera.target      = preview.target;
        camera.up          = preview.up;

        const glm::mat4 view = glm::lookAt(transform.position, camera.target, camera.up);
        glm::mat4       proj = glm::perspective(
            camera.fov, camera.aspectRatio > 0.0f ? camera.aspectRatio : aspectRatio, camera.nearClip, camera.farClip);
        proj[1][1] *= -1.0f;

        publishToolCameraView(world, entity, view, proj);
    }

    void EngineToolCameraSystem::updateViewportDragState(const EngineToolInputCaptureComponent* capture)
    {
        if (capture == nullptr)
        {
            orbitDragActive = false;
            panDragActive   = false;
            mouseLookReady  = false;
            return;
        }

        const bool acceptsInput = viewportAcceptsCameraInput(*capture);
        if (capture->orbitPressed)
            orbitDragActive = acceptsInput;
        if (!capture->orbitDown || capture->orbitReleased)
            orbitDragActive = false;

        if (capture->panPressed)
            panDragActive = acceptsInput;
        if (!capture->panDown || capture->panReleased)
            panDragActive = false;
    }

    void EngineToolCameraSystem::updateMouseLook(const EngineToolInputCaptureComponent* capture)
    {
        if (capture == nullptr || !orbitDragActive)
        {
            mouseLookReady = false;
            return;
        }

        if (mouseLookReady)
        {
            yaw -= capture->pointerDeltaX * MOUSE_LOOK_SPEED;
            pitch -= capture->pointerDeltaY * MOUSE_LOOK_SPEED;
        }

        mouseLookReady = true;
    }
    void EngineToolCameraSystem::publishToolCameraView(ECSWorld&        world,
                                                       Entity           entity,
                                                       const glm::mat4& view,
                                                       const glm::mat4& proj)
    {
        if (world.hasComponent<CameraGpuComponent>(entity))
        {
            auto& gpu      = world.getComponent<CameraGpuComponent>(entity);
            gpu.viewMatrix = view;
            gpu.projMatrix = proj;
            gpu.active     = true;
            gpu.dirty      = true;
        }
        syncActiveCameraView(world, entity, view, proj);
    }
} // namespace gts::tools
