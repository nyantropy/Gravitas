#pragma once

#include "GlmConfig.h"

// Application-facing point light descriptor.
// Position is resolved from the entity's WorldTransformComponent.
struct PointLightComponent
{
    glm::vec3 color     = {1.0f, 1.0f, 1.0f};
    float     intensity = 1.0f;

    float range    = 10.0f;
    bool  enabled  = true;
    int   priority = 0;

    // 1 preserves inverse-square attenuation. 0 keeps only the smooth range cutoff.
    float falloff = 1.0f;

    // The two highest-ranked eligible points can cast shadows in the main view.
    bool castsShadows = false;
};
