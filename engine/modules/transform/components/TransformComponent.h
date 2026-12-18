#pragma once

#include <cstdint>

#include "GlmConfig.h"

// just default transform as standard values
struct TransformComponent
{
    glm::vec3 position = glm::vec3(0.0f, 0.0f, 0.0f);
    glm::vec3 rotation = glm::vec3(0.0f, 0.0f, 0.0f);
    glm::vec3 scale    = glm::vec3(1.0f, 1.0f, 1.0f);
    uint32_t  version  = 1;

    glm::mat4 getModelMatrix() const;
};
