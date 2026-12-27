#pragma once

#include <vector>

#include "GlmConfig.h"

// Model-space corrections in prepared vertex order, shared by every primitive and view of this pose.
struct GtsClothVertexMotion
{
    glm::vec4 displacementAndInfluence{0};
    glm::vec4 rotation{0, 0, 0, 1}; // Unit quaternion (x, y, z, w).
};

struct GtsClothDeformation
{
    std::vector<GtsClothVertexMotion> vertices;
    glm::vec3                         maxDisplacement{0};
};
