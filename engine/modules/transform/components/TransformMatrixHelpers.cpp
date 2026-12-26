#include "TransformMatrixHelpers.h"

#include <gtc/quaternion.hpp>
#include <gtx/matrix_decompose.hpp>
#include <gtx/euler_angles.hpp>

namespace gts::transform
{
    glm::vec3 worldPositionFromMatrix(const glm::mat4& matrix)
    {
        return glm::vec3(matrix[3]);
    }

    bool decomposeMatrixToTransform(const glm::mat4& matrix, TransformComponent& outTransform)
    {
        glm::vec3 skew;
        glm::vec4 perspective;
        glm::quat orientation;
        glm::vec3 translation;
        glm::vec3 scale;

        if (!glm::decompose(matrix, scale, orientation, translation, skew, perspective))
            return false;

        outTransform.position = translation;
        // TransformComponent composes Rx * Ry * Rz.
        auto& rotation = outTransform.rotation;
        glm::extractEulerAngleXYZ(glm::mat4_cast(orientation), rotation.x, rotation.y, rotation.z);
        outTransform.scale = scale;
        return true;
    }

} // namespace gts::transform
