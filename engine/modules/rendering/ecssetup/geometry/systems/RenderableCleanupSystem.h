#pragma once

#include "ECSControllerSystem.h"

// Shared geometry cleanup pass. This owns teardown of renderable GPU companion
// components regardless of whether the descriptor source was static mesh,
// quad mesh, dynamic mesh, or world text.
class RenderableCleanupSystem : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;
};
