#pragma once

#include <cstdint>
#include <vector>

#include "GlmConfig.h"

// Source point IDs survive vertex splits at normal, UV and material boundaries.
struct GtsClothAttributes
{
    std::vector<uint32_t> pointIds;
    std::vector<float>    pins;
    std::vector<float>    influences;
};

struct GtsClothParticle
{
    glm::vec3  position;
    glm::uvec4 joints;
    glm::vec4  weights;
    float      pin;
};

struct GtsClothSurfaceBinding
{
    uint32_t  triangle;
    glm::vec3 barycentric;
    glm::vec3 offset;
    float     influence;
};

struct GtsModelCloth
{
    uint32_t                      garmentNode;
    uint32_t                      skinBinding;
    std::vector<GtsClothParticle> particles;
    std::vector<glm::uvec3>       triangles;
    // Combined prepared garment vertex order, including primitive seams.
    std::vector<GtsClothSurfaceBinding> bindings;
};
