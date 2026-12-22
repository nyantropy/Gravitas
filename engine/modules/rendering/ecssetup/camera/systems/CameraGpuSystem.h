#pragma once

#include "ECSControllerSystem.h"
#include "GlmConfig.h"

struct CameraDescriptionComponent;
struct CameraGpuComponent;

// Controller system — pure CPU math, no GPU resources.
// Runs every frame regardless of pause state so camera matrices stay current.
// Mirrors RenderGpuSystem for the default camera pipeline.
//
// Each frame, for every entity with CameraDescriptionComponent + CameraGpuComponent:
//   - Skips the entity if CameraOverrideComponent is present (owned by a custom
//     camera system that already wrote its matrices this frame)
//     The preferred camera now uses the same matrix calculation during late finalization.
//   - Reads WorldTransformComponent position (falls back to origin if absent)
//   - Computes view matrix via glm::lookAt
//   - Computes projection matrix via glm::perspective with renderer clip-space Y-flip
//   - Syncs the active flag from CameraDescriptionComponent
//   - Writes matrices into CameraGpuComponent and sets dirty = true
//
// Does not allocate GPU resources or descriptor sets — that is
// CameraBindingSystem's exclusive responsibility.
class CameraGpuSystem : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;

    static void sync(const CameraDescriptionComponent& desc, const glm::vec3& position, CameraGpuComponent& gpu);
};
