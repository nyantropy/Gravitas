#include "Terrain.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace gts::scene
{
    void Terrain::validate() const
    {
        if (!(size.x >= 0.5f && size.x <= 256 && size.y >= 0.5f && size.y <= 256) || cells.x < 1 || cells.x > 256 ||
            cells.y < 1 || cells.y > 256 || heights.size() != static_cast<size_t>((cells.x + 1) * (cells.y + 1)) ||
            !std::ranges::all_of(heights,
                                 [](float h)
                                 {
                                     return std::isfinite(h);
                                 }))
            throw std::invalid_argument("Invalid terrain dimensions or height samples");
    }

    DynamicMeshComponent Terrain::geometry() const
    {
        validate();
        DynamicMeshComponent mesh;
        mesh.vertices.resize(heights.size());
        mesh.indices.reserve(6 * cells.x * cells.y);
        const uint32_t stride = cells.x + 1;
        for (int z = 0; z <= cells.y; ++z)
        {
            for (int x = 0; x <= cells.x; ++x)
            {
                const uint32_t i = z * stride + x;
                auto&          v = mesh.vertices[i];
                v.texCoord       = glm::vec2(x, z) / glm::vec2(cells) * size;
                const auto p     = v.texCoord - size * 0.5f;
                v.pos            = {p.x, heights[i], p.y};
                if (x < cells.x && z < cells.y)
                    mesh.indices.insert(mesh.indices.end(), {i, i + stride, i + 1, i + 1, i + stride, i + stride + 1});
            }
        }
        return mesh;
    }
} // namespace gts::scene
