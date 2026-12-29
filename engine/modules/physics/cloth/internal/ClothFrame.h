#pragma once

#include <exception>
#include <span>
#include <vector>

#include "ClothComponent.h"
#include "ClothLayer.h"

namespace gts::physics
{
    struct ClothComponent::Frame
    {
        std::span<const GtsModelCloth>  surfaces;
        glm::vec3                       up;
        glm::vec3                       down;
        glm::vec3                       origin;
        double                          elapsed;
        bool                            needsFoldPreparation;
        std::vector<ClothLayer::Search> searches;
        std::exception_ptr              error{};

        void prepareFolds(ClothComponent& cloth);
    };
} // namespace gts::physics
