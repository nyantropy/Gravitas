#pragma once

#include "ECSControllerSystem.h"

// Explicit lifecycle pass for static mesh renderables.
// Reads StaticMeshComponent and owns only static mesh resource binding.
//
// Responsibilities:
//   - Creates or updates MeshGpuComponent
//   - Resolves mesh paths to GPU IDs on first bind and whenever they change
//   - Marks mesh representation dirty when the mesh resource changes
class StaticMeshBindingSystem : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;
};
