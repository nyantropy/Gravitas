#include "TransformComponent.h"

glm::mat4 TransformComponent::getModelMatrix() const
{
    glm::mat4 model = glm::mat4(1.0f);

    // Translate
    model = glm::translate(model, position);

    // Rotate around X, Y, Z (order matters)
    if (rotation.x != 0)
        model = glm::rotate(model, rotation.x, glm::vec3(1.0f, 0.0f, 0.0f));
    if (rotation.y != 0)
        model = glm::rotate(model, rotation.y, glm::vec3(0.0f, 1.0f, 0.0f));
    if (rotation.z != 0)
        model = glm::rotate(model, rotation.z, glm::vec3(0.0f, 0.0f, 1.0f));

    // Scale
    model = glm::scale(model, scale);

    return model;
}
