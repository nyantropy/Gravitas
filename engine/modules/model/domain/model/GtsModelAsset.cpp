#include "GtsModelAsset.h"

#include <variant>
#include <algorithm>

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

std::vector<gts::assets::AppearancePart> GtsModelAsset::appearanceParts() const
{
    std::vector<gts::assets::AppearancePart> result;
    for (size_t i = 0; i < nodes.size(); ++i)
    {
        const auto& node = nodes[i];
        if (!node.meshIndex)
            continue;
        for (const auto& primitive : meshes.at(*node.meshIndex).primitives)
        {
            const auto* material = primitive.materialIndex ? &materials.at(*primitive.materialIndex) : nullptr;
            const auto  has      = [&](GtsVertexSemantic semantic)
            {
                return std::ranges::any_of(primitive.attributes,
                                           [semantic](const auto& attribute)
                                           {
                                               return attribute.semantic == semantic && attribute.setIndex == 0;
                                           });
            };
            result.push_back({node.name,
                              material ? material->name : "",
                              has(GtsVertexSemantic::Color),
                              material && material->baseColorImage.has_value(),
                              has(GtsVertexSemantic::TexCoord),
                              i,
                              primitive.materialIndex.value_or(0)});
        }
    }
    return result;
}
