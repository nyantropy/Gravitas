#include "GtsModelValidationMath.h"

namespace gts::model::validation_detail
{
    bool hasFiniteComponents(const glm::vec3& value)
    {
        return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    }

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
            const auto& v = matrix[column];
            if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z) || !std::isfinite(v.w))
                return false;
        }
        return true;
    }

    bool multiplyFinite(const glm::mat4& left, const glm::mat4& right, glm::mat4& result)
    {
        // Keep GLM's accumulation order and check each column before storing it.
        const auto& a = left[0];
        const auto& b = left[1];
        const auto& c = left[2];
        const auto& d = left[3];
        for (glm::length_t column = 0; column < 4; ++column)
        {
            const auto& v = right[column];
            const float x = a.x * v.x + b.x * v.y + c.x * v.z + d.x * v.w;
            const float y = a.y * v.x + b.y * v.y + c.y * v.z + d.y * v.w;
            const float z = a.z * v.x + b.z * v.y + c.z * v.z + d.z * v.w;
            const float w = a.w * v.x + b.w * v.y + c.w * v.z + d.w * v.w;
            if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || !std::isfinite(w))
                return false;
            result[column] = {x, y, z, w};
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
