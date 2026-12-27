#include "ClothLayer.h"

#include <algorithm>
#include <cmath>

#include "ClosestPoints.h"
#include "ClothPattern.h"
#include "GtsModelCloth.h"
#include "TriangleProjection.h"

namespace gts::physics
{
    glm::vec3 limitedSlip(const glm::vec3& slip, float limit)
    {
        const float distance = glm::length(slip);
        return distance > limit ? slip * (limit / distance) : slip;
    }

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

        refitBounds(mesh, points);
        for (const auto& face : mesh.triangles)
        {
            const auto normal = glm::cross(points[face.y] - points[face.x], points[face.z] - points[face.x]);
            for (int k = 0; k < 3; ++k)
                normals[face[k]] += normal;
        }
    }

    void ClothLayer::refitBounds(const TriangleMeshData& mesh, std::span<const glm::vec3> points)
    {
        faceBounds.resize(mesh.triangles.size());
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
                const auto& face     = mesh.triangles[j];
                const auto& a        = points[face.x];
                const auto& b        = points[face.y];
                const auto& c        = points[face.z];
                auto&       triangle = faceBounds[j];
                triangle.minimum     = glm::min(a, glm::min(b, c));
                triangle.maximum     = glm::max(a, glm::max(b, c));
                box.minimum          = glm::min(box.minimum, triangle.minimum);
                box.maximum          = glm::max(box.maximum, triangle.maximum);
            }
        }
    }

    float ClothLayer::Bounds::distanceSquared(const Bounds& other) const
    {
        const auto gap = [](float low, float high, float otherLow, float otherHigh)
        {
            return std::max(0.0f, std::max(low - otherHigh, otherLow - high));
        };
        const float x = gap(minimum.x, maximum.x, other.minimum.x, other.maximum.x);
        const float y = gap(minimum.y, maximum.y, other.minimum.y, other.maximum.y);
        const float z = gap(minimum.z, maximum.z, other.minimum.z, other.maximum.z);
        return x * x + y * y + z * z;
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
        const Bounds             query{point, point};
        const auto               visit = [&](const auto& self, size_t index) -> void
        {
            if (query.distanceSquared(bounds[index]) >= best)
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
                if (query.distanceSquared(faceBounds[j]) >= best)
                    continue;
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

    void ClothLayer::findFolds(const GarmentPattern&      garment,
                               const GtsModelCloth&       surface,
                               std::span<const glm::vec3> points,
                               float                      thickness)
    {
        folds.clear();
        if (thickness <= 0)
            return;
        const auto& mesh = garment.mesh;
        marked.resize(points.size());
        // Keep nearby pairs through the remaining solver iterations as positions change.
        const float reach = 2.2f * thickness;
        // A weighted point moves at most as far as its fastest vertex. Either side
        // can close half the extra search distance before another tree walk is needed.
        constexpr float MotionLimit  = 0.0015f;
        const float     searchRadius = reach + 2 * MotionLimit;
        bool            rebuild      = thickness != searchedThickness || points.size() != searchPose.size();
        for (size_t i = 0; !rebuild && i < points.size(); ++i)
        {
            const auto displacement = points[i] - searchPose[i];
            rebuild                 = glm::dot(displacement, displacement) >= MotionLimit * MotionLimit;
        }

        // Both primitive pairs constrain the signed separation of two weighted points.
        const auto testPair = [&](const FoldPair& pair)
        {
            const auto  indices = pair.indices;
            const auto& a       = points[indices.x];
            const auto& b       = points[indices.y];
            const auto& c       = points[indices.z];
            const auto& d       = points[indices.w];
            glm::vec4   weights;
            glm::vec3   offset;
            bool        endpoint = false;
            if (pair.edges)
            {
                const auto      u     = (b - a) * 0.5f;
                const auto      v     = (d - c) * 0.5f;
                const auto      delta = c - a + v - u;
                const glm::vec2 t     = closestSegmentParameters(delta, u, v);
                offset                = t.x * u - t.y * v - delta;
                weights               = glm::vec4(1 - t.x, 1 + t.x, t.y - 1, -1 - t.y) * 0.5f;
                // Endpoints are covered by particle contacts.
                // Keep the pair in the search as the nearest point can slide onto the edge.
                endpoint = std::abs(t.x) >= 1 || std::abs(t.y) >= 1;
            }
            else
            {
                const auto hit = math::projectOntoTriangle(a, b, c, d);
                weights        = {1, -hit.barycentric};
                offset         = hit.offset;
            }
            const float square = glm::dot(offset, offset);
            if (rebuild && square < searchRadius * searchRadius)
                pairs.push_back(pair);
            if (endpoint || square >= reach * reach)
                return;
            glm::vec3 rest(0);
            glm::vec4 mobility(0);
            for (int k = 0; k < 4; ++k)
            {
                const auto i = indices[k];
                rest += weights[k] * mesh.vertices[i];
                if (surface.particles[i].pin < 1)
                    mobility[k] = weights[k];
            }
            const float mass = glm::dot(mobility, mobility);
            if (mass < 1.e-6f)
                return;
            // Keep the side occupied before a crossing. Fall back to the bind pose for coincidence.
            if (square < 1.e-16f)
                offset = rest;
            // Allow compressed folds to fit between body and outer contacts. Close neighbours
            // in the bind pose must also be able to move without inflating the fabric.
            const float distance = std::min(1.5f * thickness, 0.65f * glm::length(rest));
            if (distance < 1.e-8f)
                return;
            // A tiny movable fraction alongside fixed pins would amplify the correction.
            mobility /= std::max(mass, 0.25f);
            folds.push_back({indices, weights, mobility, glm::normalize(offset), distance});
        };

        if (!rebuild)
        {
            for (const auto& pair : pairs)
                testPair(pair);
            return;
        }

        refitBounds(mesh, points);
        searchPose.assign(points.begin(), points.end());
        searchedThickness = thickness;
        pairs.clear();
        const auto close = [&](const Bounds& a, const Bounds& b)
        {
            return a.distanceSquared(b) < searchRadius * searchRadius;
        };
        const auto particlesAgainstFace = [&](size_t a, size_t b)
        {
            const auto& face = mesh.triangles[b];
            for (int k = 0; k < 3; ++k)
            {
                if (!garment.features[a].particles[k])
                    continue;
                const auto i = mesh.triangles[a][k];
                if (i == face.x || i == face.y || i == face.z)
                    continue;
                const auto& point = points[i];
                if (!close({point, point}, faceBounds[b]))
                    continue;
                testPair({.indices = {i, face}});
            }
        };
        // Visit unordered leaf pairs once, including pairs in the same leaf.
        const auto visit = [&](const auto& recurse, size_t left, size_t right) -> void
        {
            if (!close(bounds[left], bounds[right]))
                return;
            const auto& a = mesh.nodes[left];
            const auto& b = mesh.nodes[right];
            if (!a.count && left == right)
            {
                recurse(recurse, a.first, a.first);
                recurse(recurse, a.first, a.first + 1);
                recurse(recurse, a.first + 1, a.first + 1);
                return;
            }
            if (!a.count)
            {
                recurse(recurse, right, a.first);
                recurse(recurse, right, a.first + 1);
                return;
            }
            if (!b.count)
            {
                recurse(recurse, left, b.first);
                recurse(recurse, left, b.first + 1);
                return;
            }

            for (size_t i = a.first; i < a.first + a.count; ++i)
                for (size_t j = left == right ? i + 1 : b.first; j < b.first + b.count; ++j)
                {
                    if (!close(faceBounds[i], faceBounds[j]))
                        continue;
                    const auto& f = mesh.triangles[i];
                    const auto& g = mesh.triangles[j];
                    particlesAgainstFace(i, j);
                    particlesAgainstFace(j, i);
                    for (int k = 0; k < 3; ++k)
                    {
                        if (!garment.features[i].edges[k])
                            continue;
                        const auto   x = f[k], y = f[(k + 1) % 3];
                        const Bounds edge{glm::min(points[x], points[y]), glm::max(points[x], points[y])};
                        if (!close(edge, faceBounds[j]))
                            continue;
                        for (int m = 0; m < 3; ++m)
                        {
                            if (!garment.features[j].edges[m])
                                continue;
                            const auto z = g[m], w = g[(m + 1) % 3];
                            if (x == z || x == w || y == z || y == w)
                                continue;
                            if (!close(edge, {glm::min(points[z], points[w]), glm::max(points[z], points[w])}))
                                continue;
                            testPair({.indices = {x, y, z, w}, .edges = true});
                        }
                    }
                }
        };
        visit(visit, 0, 0);
    }

    std::span<const uint32_t> ClothLayer::separateFolds(std::span<glm::vec3> points, float friction)
    {
        moved.clear();
        for (const auto& fold : folds)
        {
            glm::vec3 offset(0);
            for (int k = 0; k < 4; ++k)
                offset += fold.weights[k] * points[fold.indices[k]];
            const float distance = glm::dot(offset, fold.normal);
            // Relax competing contacts so a tight fold settles instead of bouncing between sides.
            const float depth = 0.7f * std::min(fold.gap - distance, fold.gap);
            if (depth <= 1.e-6f)
                continue;
            const auto tangent    = offset - distance * fold.normal;
            const auto correction = depth * fold.normal - limitedSlip(tangent, friction * depth);
            for (int k = 0; k < 4; ++k)
            {
                if (fold.mobility[k] == 0)
                    continue;
                const auto i = fold.indices[k];
                points[i] += fold.mobility[k] * correction;
                if (!marked[i])
                {
                    marked[i] = 1;
                    moved.push_back(i);
                }
            }
        }
        for (const auto i : moved)
            marked[i] = 0;
        return moved;
    }
} // namespace gts::physics
