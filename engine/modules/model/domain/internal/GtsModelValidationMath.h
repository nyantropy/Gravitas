#pragma once

#include <cmath>
#include <span>
#include "GlmConfig.h"
#include <gtc/quaternion.hpp>

namespace gts::model::validation_detail
{
    template <class T> bool hasFiniteComponents(const T& value)
    {
        for (glm::length_t component = 0; component < value.length(); ++component)
        {
            if (!std::isfinite(value[component]))
                return false;
        }
        return true;
    }

    bool hasFiniteComponents(const glm::vec3& value);
    bool hasFiniteValues(std::span<const float> values);
    bool hasFiniteElements(const glm::mat4& matrix);
    bool multiplyFinite(const glm::mat4& left, const glm::mat4& right, glm::mat4& result);
    bool hasAffineBottomRow(const glm::mat4& matrix);
    bool hasUnitQuaternionMagnitude(const glm::quat& rotation);
} // namespace gts::model::validation_detail
