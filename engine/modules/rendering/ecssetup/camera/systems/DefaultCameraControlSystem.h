#pragma once

#include "ECSControllerSystem.h"

// Baseline orbit camera installed automatically by gts::rendering::installRendererFeature().
// Binds arrow keys to zoom/orbit on first update.
// Default bindings are installed during rendering runtime setup.
// Skips any camera entity marked with CameraControlOverrideComponent so that
// application-specific control systems take over.
// Note: CameraOverrideComponent (GPU matrix ownership) is orthogonal and not checked here.
// Rendering now owns both ordinary and late matrix updates.
class DefaultCameraControlSystem : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;
};
