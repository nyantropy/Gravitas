#include "EngineToolCameraSystem.h"
#include "RenderingControllerContext.h"
#include <cmath>
#include "GlmConfig.h"
#include "CameraControlOverrideComponent.h"
#include "CameraDescriptionComponent.h"
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "EngineToolCameraStateComponent.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolStateComponent.h"
#include "EngineToolViewportCameraControl.h"
#include "RendererCameraSceneFeature.h"
#include "RenderViewportComponent.h"
#include "ToolEntityLabelComponent.h"
#include "TransformComponent.h"
#include "TransformDirtyHelpers.h"
#include "TransformHierarchyHelpers.h"
#include "TransformMatrixHelpers.h"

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
            state.previousActiveCamera = INVALID_ENTITY;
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
            if (ctx.world.hasAny<EngineToolCameraStateComponent>())
            {
                EngineToolCameraStateComponent& cameraState = ctx.world.getSingleton<EngineToolCameraStateComponent>();
                if (cameraState.active)
                    deactivate(ctx.world, cameraState, activeAspect);
            }
            return;
        }

        ensureToolCameraState(ctx.world, activeAspect);
        EngineToolCameraStateComponent& cameraState = ctx.world.getSingleton<EngineToolCameraStateComponent>();

        if (!cameraState.active)
            activate(ctx.world, cameraState);

        updateActiveToolCamera(ctx, cameraState, activeAspect);
    }

    bool EngineToolCameraSystem::isValidCameraEntity(ECSWorld& world, Entity entity)
    {
        return entity != INVALID_ENTITY && world.hasComponent<TransformComponent>(entity) &&
               world.hasComponent<CameraDescriptionComponent>(entity);
    }

    glm::vec3 EngineToolCameraSystem::safeForward(const glm::vec3& value)
    {
        if (glm::dot(value, value) <= 0.000001f)
            return {0.0f, 0.0f, -1.0f};
        return glm::normalize(value);
    }

    void EngineToolCameraSystem::activate(ECSWorld& world, EngineToolCameraStateComponent& state)
    {
        const Entity toolCamera = state.toolCameraEntity;

        Entity currentCamera = INVALID_ENTITY;
        world.forEach<CameraDescriptionComponent>(
            [&](Entity entity, CameraDescriptionComponent& camera)
            {
                if (currentCamera != INVALID_ENTITY || entity == toolCamera || !camera.active)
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

        TransformComponent&         toolTransform = world.getComponent<TransformComponent>(toolCamera);
        CameraDescriptionComponent& toolDesc      = world.getComponent<CameraDescriptionComponent>(toolCamera);

        if (currentCamera != INVALID_ENTITY)
        {
            const CameraDescriptionComponent& sourceDesc =
                world.getComponent<CameraDescriptionComponent>(currentCamera);
            const glm::vec3 sourcePosition =
                gts::transform::worldPositionFromMatrix(gts::transform::resolvedWorldMatrix(world, currentCamera));
            const glm::vec3 forward        = safeForward(sourceDesc.target - sourcePosition);

            toolTransform.position = sourcePosition;
            gts::transform::markDirty(world, toolCamera);
            toolDesc.fov      = sourceDesc.fov;
            toolDesc.nearClip = sourceDesc.nearClip;
            toolDesc.farClip  = sourceDesc.farClip;

            yaw   = std::atan2(-forward.x, -forward.z);
            pitch = glm::clamp(std::asin(glm::clamp(forward.y, -1.0f, 1.0f)), MIN_PITCH, MAX_PITCH);
        }
    }

    void EngineToolCameraSystem::deactivate(ECSWorld& world, EngineToolCameraStateComponent& state, float aspectRatio)
    {
        if (world.hasComponent<CameraDescriptionComponent>(state.toolCameraEntity))
            world.getComponent<CameraDescriptionComponent>(state.toolCameraEntity).active = false;

        if (world.hasComponent<CameraDescriptionComponent>(state.previousActiveCamera))
        {
            auto& camera       = world.getComponent<CameraDescriptionComponent>(state.previousActiveCamera);
            camera.active      = true;
            camera.aspectRatio = aspectRatio;
        }
        gts::rendering::finalizeCameraView(world, INVALID_ENTITY);
        state.active               = false;
        state.previousActiveCamera = INVALID_ENTITY;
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

        gts::rendering::finalizeCameraView(ctx.world, state.toolCameraEntity);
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
} // namespace gts::tools
