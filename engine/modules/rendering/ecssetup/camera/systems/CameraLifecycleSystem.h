#pragma once

#include "ECSControllerSystem.h"

// Controller system that owns the descriptor -> GPU companion lifecycle for cameras.
// It only processes queued camera entities and performs structural mutation through
// the world command buffer so steady-state frames are O(1).
class CameraLifecycleSystem : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;
};
