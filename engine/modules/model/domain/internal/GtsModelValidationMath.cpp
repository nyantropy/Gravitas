#include "GtsModelValidationMath.h"

namespace gts::model::validation_detail
{
    bool hasFiniteValues(std::span<const float> values)
    {
        for (const float value : values)
            if (!std::isfinite(value))
                return false;
        return true;
    }

    bool hasFiniteElements(const glm::mat4& matrix)
    {
        for (glm::length_t column = 0; column < 4; ++column)
        {
            if (!hasFiniteComponents(matrix[column]))
                return false;
        }
        return true;
    }

    bool hasAffineBottomRow(const glm::mat4& matrix)
    {
        return matrix[0][3] == 0.0f && matrix[1][3] == 0.0f && matrix[2][3] == 0.0f && matrix[3][3] == 1.0f;
    }

    bool hasUnitQuaternionMagnitude(const glm::quat& rotation)
    {
        double squaredLength = 0.0;
        for (glm::length_t componentIndex = 0; componentIndex < rotation.length(); ++componentIndex)
        {
            const double component = rotation[componentIndex];
            squaredLength += component * component;
        }
        return std::abs(squaredLength - 1.0) <= 0.0001;
    }
} // namespace gts::model::validation_detail
