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
    namespace
    {
        bool validColor(const glm::vec3& color)
        {
            return glm::all(glm::greaterThanEqual(color, glm::vec3(0))) &&
                   glm::all(glm::lessThanEqual(color, glm::vec3(1)));
        }

        void writeSamples(const Terrain& patch, DynamicMeshComponent& mesh)
        {
            for (size_t i = 0; i < patch.heights.size(); ++i)
            {
                auto& vertex = mesh.vertices[i];
                vertex.pos.y = patch.heights[i];
                vertex.color = glm::vec4(patch.colors.empty() ? patch.tint : patch.tint * patch.colors[i], 1);
            }
        }
    } // namespace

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
        if (!validColor(tint) || (!colors.empty() && colors.size() != heights.size()) ||
            !std::ranges::all_of(colors, validColor))
            throw std::invalid_argument("Expected one RGB color in [0,1] per terrain sample");
    }

    float Terrain::heightAt(glm::vec2 local) const
    {
        const auto p      = glm::clamp(local / size + 0.5f, glm::vec2(0), glm::vec2(1)) * glm::vec2(cells);
        const auto base   = glm::min(glm::ivec2(p), cells - 1);
        const auto w      = p - glm::vec2(base);
        const int  stride = cells.x + 1;
        const int  i      = base.y * stride + base.x;
        // Match the diagonal used by geometry(), including on non-planar quads.
        if (w.x + w.y <= 1)
            return heights.at(i) * (1 - w.x - w.y) + heights.at(i + 1) * w.x + heights.at(i + stride) * w.y;
        return heights.at(i + stride + 1) * (w.x + w.y - 1) + heights.at(i + 1) * (1 - w.y) +
               heights.at(i + stride) * (1 - w.x);
    }

    bool Terrain::stamp(glm::vec2 centre, const TerrainBrush& brush)
    {
        if (brush.tool == TerrainTool::Off)
            return false;
        if (!(brush.radius > 0 && std::isfinite(brush.radius) && brush.strength > 0 && brush.strength <= 1 &&
              brush.falloff >= 0 && brush.falloff <= 1 && brush.border >= 0 && std::isfinite(brush.level) &&
              std::isfinite(centre.x) && std::isfinite(centre.y) && validColor(brush.color)))
            throw std::invalid_argument("Invalid terrain brush");
        const auto spacing = size / glm::vec2(cells);
        const auto grid    = (centre + size * 0.5f) / spacing;
        const auto extent  = brush.radius / spacing;
        const auto first   = glm::ivec2(glm::clamp(glm::ceil(grid - extent), glm::vec2(0), glm::vec2(cells)));
        const auto last    = glm::ivec2(glm::clamp(glm::floor(grid + extent), glm::vec2(0), glm::vec2(cells)));
        if (first.x > last.x || first.y > last.y)
            return false;
        const int stride = cells.x + 1;
        // Smooth from the untouched rows under the brush, including the neighbours on both sides.
        const int          start = std::max(0, first.y - 1) * stride;
        std::vector<float> original;
        if (brush.tool == TerrainTool::Smooth)
        {
            const int end = std::min(cells.y + 1, last.y + 2) * stride;
            if (heights.size() < static_cast<size_t>(end))
                throw std::invalid_argument("Missing terrain samples");
            original.assign(heights.begin() + start, heights.begin() + end);
        }
        bool changed = false;
        for (int z = first.y; z <= last.y; ++z)
            for (int x = first.x; x <= last.x; ++x)
            {
                const auto p    = glm::vec2(x, z) * spacing - size * 0.5f;
                const auto edge = size * 0.5f - glm::abs(p);
                if (brush.border > 0 && glm::min(edge.x, edge.y) <= brush.border)
                    continue;
                const float d = glm::distance(p, centre) / brush.radius;
                if (d >= 1)
                    continue;
                const float weight =
                    brush.strength * (brush.falloff == 0 ? 1 : glm::smoothstep(0.f, brush.falloff, 1 - d));
                const int   i      = z * stride + x;
                auto&       h      = heights.at(i);
                const float before = h;
                switch (brush.tool)
                {
                case TerrainTool::Paint:
                {
                    const auto current = colors.empty() ? glm::vec3(1) : colors.at(i);
                    const auto color   = glm::mix(current, brush.color, weight);
                    if (color == current)
                        break;
                    if (colors.empty())
                        colors.resize(heights.size(), glm::vec3(1));
                    changed   = true;
                    colors[i] = color;
                    break;
                }
                case TerrainTool::Raise:
                    h += weight * 0.2f;
                    break;
                case TerrainTool::Lower:
                    h -= weight * 0.2f;
                    break;
                case TerrainTool::Flatten:
                    h = glm::mix(h, brush.level, weight);
                    break;
                case TerrainTool::Restore:
                    h = glm::mix(h, 0.f, weight);
                    break;
                case TerrainTool::Smooth:
                {
                    const int   j       = i - start;
                    const float average = (original[x ? j - 1 : j] + original[x < cells.x ? j + 1 : j] +
                                           original[z ? j - stride : j] + original[z < cells.y ? j + stride : j]) *
                                          0.25f;
                    h                   = glm::mix(h, average, weight);
                    break;
                }
                case TerrainTool::Off:
                    break;
                }
                changed |= before != h;
            }
        return changed;
    }

    void Terrain::resample(glm::ivec2 resolution)
    {
        validate();
        if (resolution.x < 1 || resolution.x > 256 || resolution.y < 1 || resolution.y > 256)
            throw std::invalid_argument("Terrain needs between 1 and 256 cells per axis");
        std::vector<float>     samples;
        std::vector<glm::vec3> paint;
        samples.reserve((resolution.x + 1) * (resolution.y + 1));
        for (int z = 0; z <= resolution.y; ++z)
            for (int x = 0; x <= resolution.x; ++x)
            {
                const auto p           = glm::vec2(x * cells.x, z * cells.y) / glm::vec2(resolution);
                const auto base        = glm::min(glm::ivec2(p), cells - 1);
                const auto w           = p - glm::vec2(base);
                const int  stride      = cells.x + 1;
                const int  i           = base.y * stride + base.x;
                const auto interpolate = [&](const auto& data)
                {
                    return glm::mix(glm::mix(data[i], data[i + 1], w.x),
                                    glm::mix(data[i + stride], data[i + stride + 1], w.x),
                                    w.y);
                };
                samples.push_back(interpolate(heights));
                if (!colors.empty())
                    paint.push_back(interpolate(colors));
            }
        cells   = resolution;
        heights = std::move(samples);
        colors  = std::move(paint);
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
                v.pos            = {p.x, 0, p.y};
                if (x < cells.x && z < cells.y)
                    mesh.indices.insert(mesh.indices.end(), {i, i + stride, i + 1, i + 1, i + stride, i + stride + 1});
            }
        }
        writeSamples(*this, mesh);
        return mesh;
    }

    void Terrain::apply(ECSWorld& world, Entity entity, Entity parent) const
    {
        const auto* current = world.hasComponent<DynamicMeshComponent>(entity)
                                  ? &world.getComponent<DynamicMeshComponent>(entity)
                                  : nullptr;
        // The first cell's second index is the row stride. The last UV spans the full footprint.
        const bool reuseGrid = current && current->vertices.size() == heights.size() && current->indices.size() >= 3 &&
                               current->indices[1] == static_cast<uint32_t>(cells.x) + 1 &&
                               current->vertices.back().texCoord == size;
        DynamicMeshComponent replacement;
        if (reuseGrid)
            validate();
        else
            replacement = geometry();

        const auto height = [](const GtsStaticVertex& vertex)
        {
            return vertex.pos.y;
        };
        if (!reuseGrid || !std::ranges::equal(current->vertices, heights, {}, height))
        {
            const auto&            mesh = reuseGrid ? *current : replacement;
            std::vector<glm::vec3> positions;
            positions.reserve(heights.size());
            for (size_t i = 0; i < heights.size(); ++i)
            {
                const auto& p = mesh.vertices[i].pos;
                positions.emplace_back(p.x, heights[i], p.z);
            }
            physics::TriangleMesh surface;
            if (reuseGrid)
            {
                const auto& shape = world.getComponent<ColliderComponent>(entity).shapes.front();
                surface           = std::get<physics::TriangleMesh>(shape.geometry).refitted(std::move(positions));
            }
            else
                surface = physics::TriangleMesh{std::move(positions), mesh.indices};
            physics::setStaticColliders(world, entity, parent, {{surface}});
        }

        if (!current)
        {
            world.addComponent(entity, rendering::sharedSurfaceMaterialReference(world, {}));
            world.addComponent(entity, std::move(replacement));
            return;
        }

        auto& mesh = world.getComponent<DynamicMeshComponent>(entity);
        if (reuseGrid)
            writeSamples(*this, mesh);
        else
        {
            replacement.geometryVersion = mesh.geometryVersion;
            mesh                        = std::move(replacement);
        }
        rendering::markDynamicMeshChanged(world, entity);
    }
} // namespace gts::scene
