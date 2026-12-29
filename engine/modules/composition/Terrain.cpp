#include "Terrain.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>
#include "ColliderComponent.h"
#include "ECSWorld.h"
#include "MaterialReferenceHelpers.h"
#include "TriangleMesh.h"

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

    void Terrain::resample(glm::ivec2 resolution)
    {
        validate();
        if (resolution.x < 1 || resolution.x > 256 || resolution.y < 1 || resolution.y > 256)
            throw std::invalid_argument("Terrain needs between 1 and 256 cells per axis");
        std::vector<float> samples;
        samples.reserve((resolution.x + 1) * (resolution.y + 1));
        for (int z = 0; z <= resolution.y; ++z)
            for (int x = 0; x <= resolution.x; ++x)
            {
                const auto p      = glm::vec2(x * cells.x, z * cells.y) / glm::vec2(resolution);
                const auto base   = glm::min(glm::ivec2(p), cells - 1);
                const auto w      = p - glm::vec2(base);
                const int  stride = cells.x + 1;
                const int  i      = base.y * stride + base.x;
                samples.push_back(glm::mix(glm::mix(heights[i], heights[i + 1], w.x),
                                           glm::mix(heights[i + stride], heights[i + stride + 1], w.x),
                                           w.y));
            }
        cells   = resolution;
        heights = std::move(samples);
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

    void Terrain::apply(ECSWorld& world, Entity entity, Entity parent) const
    {
        auto                   mesh = geometry();
        std::vector<glm::vec3> positions;
        positions.reserve(mesh.vertices.size());
        for (const auto& vertex : mesh.vertices)
            positions.push_back(vertex.pos);
        physics::setStaticColliders(
            world, entity, parent, {{physics::TriangleMesh{std::move(positions), mesh.indices}}});

        if (world.hasComponent<DynamicMeshComponent>(entity))
        {
            auto& current        = world.getComponent<DynamicMeshComponent>(entity);
            mesh.geometryVersion = current.geometryVersion;
            current              = std::move(mesh);
            rendering::markDynamicMeshChanged(world, entity);
        }
        else
        {
            world.addComponent(entity, rendering::sharedSurfaceMaterialReference(world, {}));
            world.addComponent(entity, std::move(mesh));
        }
    }
} // namespace gts::scene
