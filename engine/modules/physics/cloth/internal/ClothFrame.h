#pragma once

#include "ClothComponent.h"

namespace gts::physics
{
    struct ClothComponent::Frame
    {
        std::span<const GtsModelCloth> surfaces;
        glm::vec3                      up;
        glm::vec3                      down;
        glm::vec3                      origin;
        double                         elapsed;
    };
} // namespace gts::physics
