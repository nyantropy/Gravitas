#include "GtsModelAsset.h"

#include <variant>

std::span<const glm::vec3> GtsModelPrimitive::positions() const
{
    for (const auto& attribute : attributes)
    {
        if (attribute.semantic == GtsVertexSemantic::Position && attribute.setIndex == 0)
            if (const auto* values = std::get_if<std::vector<glm::vec3>>(&attribute.values))
                return *values;
    }
    return {};
}
