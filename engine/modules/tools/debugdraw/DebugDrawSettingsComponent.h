#pragma once

#include "ECSWorld.h"

namespace gts::debugdraw
{
    struct DebugDrawSettingsComponent
    {
        bool enabled        = true;
        bool selectedBounds = true;
        bool allBounds      = false;
        bool transformAxes  = true;
        bool showCameras    = false;
        bool cameraFrustum  = false;
        bool pickRay        = false;

        float lineThickness = 0.025f;
        float axisLength    = 1.35f;
        float pickRayLength = 30.0f;
    };

    DebugDrawSettingsComponent& ensureSettings(ECSWorld& world);
} // namespace gts::debugdraw
