#pragma once

#include <cstdint>
#include <string>

#include "ECSWorld.h"
#include "Entity.h"

namespace gts::debugdraw
{
    struct ColliderHighlight
    {
        // The inspector uses one-based shape numbers. Zero shows the roles of every shape.
        uint32_t    shape  = 0;
        Entity      entity = INVALID_ENTITY;
        std::string manifest;
    };

    struct DebugDrawSettingsComponent
    {
        bool enabled        = true;
        bool selectedBounds = true;
        bool allBounds      = false;
        bool transformAxes  = true;
        bool showCameras    = false;
        bool showColliders  = false;
        bool cameraFrustum  = false;
        bool pickRay        = false;

        ColliderHighlight colliderHighlight;

        float lineThickness = 0.025f;
        float axisLength    = 1.35f;
        float pickRayLength = 30.0f;

        void resetGuides();
    };

    DebugDrawSettingsComponent& ensureSettings(ECSWorld& world);
} // namespace gts::debugdraw
