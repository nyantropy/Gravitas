#pragma once

#include "GlmConfig.h"
#include "TransformComponent.h"

namespace gts::transform
{
    glm::vec3 worldPositionFromMatrix(const glm::mat4& matrix);

    bool decomposeMatrixToTransform(const glm::mat4& matrix, TransformComponent& outTransform);

} // namespace gts::transform
