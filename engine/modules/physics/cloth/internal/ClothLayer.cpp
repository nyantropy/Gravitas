#include "ClothLayer.h"

#include <cmath>

#include "TriangleProjection.h"

namespace gts::physics
{
    void ClothLayer::refit(const TriangleMeshData&    mesh,
                           std::span<const glm::vec3> points,
                           std::span<const glm::vec3> previous,
                           float                      thickness)
    {
        tree   = &mesh;
        margin = thickness;
        positions.assign(points.begin(), points.end());
        normals.assign(points.size(), glm::vec3(0));
        travel.resize(previous.size());
        for (size_t i = 0; i < previous.size(); ++i)
            travel[i] = points[i] - previous[i];

        // Children follow parents in the immutable median-split tree.
        bounds.resize(mesh.nodes.size());
        for (size_t i = bounds.size(); i-- > 0;)
        {
            auto&       box  = bounds[i];
            const auto& node = mesh.nodes[i];
            if (!node.count)
            {
                const auto& a = bounds[node.first];
                const auto& b = bounds[node.first + 1];
                box           = {glm::min(a.minimum, b.minimum), glm::max(a.maximum, b.maximum)};
                continue;
            }

            box.minimum = box.maximum = points[mesh.triangles[node.first].x];
            for (size_t j = node.first; j < node.first + node.count; ++j)
            {
                const auto& face   = mesh.triangles[j];
                const auto  normal = glm::cross(points[face.y] - points[face.x], points[face.z] - points[face.x]);
                for (int k = 0; k < 3; ++k)
                {
                    normals[face[k]] += normal;
                    box.minimum = glm::min(box.minimum, points[face[k]]);
                    box.maximum = glm::max(box.maximum, points[face[k]]);
                }
            }
        }
    }

    LayerContact ClothLayer::contact(const glm::vec3& point, float thickness) const
    {
        LayerContact hit;
        if (!tree)
            return hit;
        const float gap = margin + thickness;
        // Look a little behind the surface to recover a crossing without catching distant folds.
        const float              reach   = gap + 0.02f;
        float                    best    = reach * reach;
        const glm::uvec3*        closest = nullptr;
        math::TriangleProjection projection{};
        const auto               visit = [&](const auto& self, size_t index) -> void
        {
            const auto& box   = bounds[index];
            const auto  delta = point - glm::clamp(point, box.minimum, box.maximum);
            if (glm::dot(delta, delta) >= best)
                return;
            const auto& node = tree->nodes[index];
            if (!node.count)
            {
                self(self, node.first);
                self(self, node.first + 1);
                return;
            }
            for (size_t j = node.first; j < node.first + node.count; ++j)
            {
                const auto& face      = tree->triangles[j];
                const auto& a         = positions[face.x];
                const auto& b         = positions[face.y];
                const auto& c         = positions[face.z];
                const auto  candidate = math::projectOntoTriangle(point, a, b, c);
                const float square    = glm::dot(candidate.offset, candidate.offset);
                if (square < best)
                {
                    best       = square;
                    closest    = &face;
                    projection = candidate;
                }
            }
        };
        visit(visit, 0);
        if (!closest)
            return hit;

        // A shared edge needs one outward direction even when the adjacent faces form a sharp crease.
        for (int k = 0; k < 3; ++k)
        {
            const auto i = (*closest)[k];
            hit.normal += projection.barycentric[k] * normals[i];
            if (!travel.empty())
                hit.travel += projection.barycentric[k] * travel[i];
        }
        const float square = glm::dot(hit.normal, hit.normal);
        if (square < 1e-16f)
            return {};
        hit.normal /= std::sqrt(square);
        const float separation = glm::dot(hit.normal, projection.offset);
        // Outside an open hem use the actual closest point, not an infinite face plane.
        if (separation >= 0 && best > 1e-16f)
        {
            const float distance = std::sqrt(best);
            if (distance >= gap)
                return {};
            hit.normal = projection.offset / distance;
            hit.depth  = gap - distance;
        }
        else
            hit.depth = gap - separation;
        return hit;
    }
} // namespace gts::physics
