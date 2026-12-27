#include "ClothLayer.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <iterator>
#include <utility>

#include "ClosestPoints.h"
#include "ClothPattern.h"
#include "GtsModelCloth.h"
#include "TriangleProjection.h"
#include "threading/ThreadPool.h"

namespace gts::physics
{
    namespace
    {
        glm::vec3 lowerCorner(const glm::vec3& a, const glm::vec3& b)
        {
            return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)};
        }

        glm::vec3 upperCorner(const glm::vec3& a, const glm::vec3& b)
        {
            return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)};
        }
    } // namespace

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
                box           = {lowerCorner(a.minimum, b.minimum), upperCorner(a.maximum, b.maximum)};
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
                triangle.minimum     = lowerCorner(a, lowerCorner(b, c));
                triangle.maximum     = upperCorner(a, upperCorner(b, c));
                box.minimum          = lowerCorner(box.minimum, triangle.minimum);
                box.maximum          = upperCorner(box.maximum, triangle.maximum);
            }
        }
    }

    float ClothLayer::Bounds::distanceSquared(const glm::vec3& point) const
    {
        const auto gap = [](float low, float high, float value)
        {
            if (value < low)
                return low - value;
            return value > high ? value - high : 0.0f;
        };
        const float x = gap(minimum.x, maximum.x, point.x);
        const float y = gap(minimum.y, maximum.y, point.y);
        const float z = gap(minimum.z, maximum.z, point.z);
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
        const auto               visit = [&](const auto& self, size_t index) -> void
        {
            if (bounds[index].distanceSquared(point) >= best)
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
                if (faceBounds[j].distanceSquared(point) >= best)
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
        for (auto& region : regions)
            region.folds.clear();
        if (thickness <= 0)
            return;
        const auto& mesh = garment.mesh;
        marked.resize(points.size());
        // Keep nearby pairs through the remaining solver iterations as positions change.
        const float reach = 2.2f * thickness;
        // A weighted point moves at most as far as its fastest vertex. Either side
        // can close half the extra search distance before another tree walk is needed.
        constexpr float SearchPadding = 0.010f;
        const float     searchRadius  = reach + SearchPadding;
        bool            rebuild       = thickness != searchedThickness || points.size() != searchPose.size();
        if (!rebuild && !points.empty())
        {
            // A common translation cannot close a gap. Bound relative motion by the
            // diagonal of the box containing all displacements since the search.
            glm::vec3 low  = points.front() - searchPose.front();
            glm::vec3 high = low;
            for (size_t i = 1; i < points.size(); ++i)
            {
                const auto displacement = points[i] - searchPose[i];
                low                     = lowerCorner(low, displacement);
                high                    = upperCorner(high, displacement);
            }
            const auto span = high - low;
            rebuild         = glm::dot(span, span) >= SearchPadding * SearchPadding;
        }

        // Both primitive pairs constrain the signed separation of two weighted points.
        const auto testPair = [&](FoldRegion& region, const FoldPair& pair)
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
            {
                const auto axis = square > 1.e-16f ? offset / std::sqrt(square) : glm::vec3(0);
                region.pairs.push_back({indices, pair.edges, axis});
            }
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
            region.folds.push_back({indices, weights, mobility, glm::normalize(offset), distance});
        };

        if (!rebuild)
        {
            for (auto& region : regions)
                for (const auto& pair : region.pairs)
                {
                    // The previous closest direction can still prove separation.
                    // Project relative to the first point so its coordinate is zero.
                    const auto& indices = pair.indices;
                    const auto& origin  = points[indices.x];
                    const auto  project = [&](uint32_t index)
                    {
                        const auto& p = points[index];
                        return (p.x - origin.x) * pair.axis.x + (p.y - origin.y) * pair.axis.y +
                               (p.z - origin.z) * pair.axis.z;
                    };
                    const float b     = project(indices.y);
                    const float lower = pair.edges ? std::min(0.f, b) : 0.f;
                    const float limit = lower - reach;
                    if ((pair.edges || b < limit) && project(indices.z) < limit && project(indices.w) < limit)
                        continue;
                    testPair(region, pair);
                }
            return;
        }

        refitBounds(mesh, points);
        searchPose.clear();
        for (auto& region : regions)
            region.pairs.clear();
        // A diagonal edge can have a large axis-aligned box. Also bound it
        // along the four diagonals of a cube before testing segment distance.
        diagonals.resize(points.size());
        for (size_t i = 0; i < points.size(); ++i)
        {
            const auto& p = points[i];
            diagonals[i]  = {p.x + p.y + p.z, p.x + p.y - p.z, p.x - p.y + p.z, p.x - p.y - p.z};
        }
        edgeBounds.resize(garment.stretch.size());
        const auto* edges = garment.stretch.data();
        auto*       boxes = edgeBounds.data();
        for (size_t i = 0; i < edgeBounds.size(); ++i)
        {
            const auto& edge   = edges[i];
            const auto& a      = points[edge.first];
            const auto& b      = points[edge.second];
            auto&       box    = boxes[i];
            box.axes           = {lowerCorner(a, b), upperCorner(a, b)};
            const auto& first  = diagonals[edge.first].values;
            const auto& second = diagonals[edge.second].values;
            for (size_t j = 0; j < std::size(first); ++j)
            {
                box.low.values[j]  = std::min(first[j], second[j]);
                box.high.values[j] = std::max(first[j], second[j]);
            }
        }

        // Axis tests reject distant pairs before computing their exact separation.
        const auto close = [searchRadius](const Bounds& a, const Bounds& b)
        {
            return a.minimum.y < b.maximum.y + searchRadius && b.minimum.y < a.maximum.y + searchRadius &&
                   a.minimum.x < b.maximum.x + searchRadius && b.minimum.x < a.maximum.x + searchRadius &&
                   a.minimum.z < b.maximum.z + searchRadius && b.minimum.z < a.maximum.z + searchRadius;
        };
        const float diagonalPadding      = std::sqrt(3.f) * searchRadius;
        const auto* featuresByFace       = garment.features.data();
        const auto* triangles            = faceBounds.data();
        const auto  particlesAgainstFace = [&](FoldRegion& region, size_t a, size_t b)
        {
            const auto& face     = mesh.triangles[b];
            const auto& features = featuresByFace[a];
            for (size_t k = 0; k < features.particleCount; ++k)
            {
                const auto i = features.particles[k];
                if (i == face.x || i == face.y || i == face.z)
                    continue;
                const auto& point = points[i];
                if (!close({point, point}, triangles[b]))
                    continue;
                testPair(region, {.indices = {i, face}});
            }
        };
        // Visit unordered leaf pairs once, including pairs in the same leaf.
        const auto visit = [&](const auto& recurse, FoldRegion& region, size_t left, size_t right) -> void
        {
            if (!close(bounds[left], bounds[right]))
                return;
            const auto& a = mesh.nodes[left];
            const auto& b = mesh.nodes[right];
            if (!a.count && left == right)
            {
                recurse(recurse, region, a.first, a.first);
                recurse(recurse, region, a.first, a.first + 1);
                recurse(recurse, region, a.first + 1, a.first + 1);
                return;
            }
            if (!a.count)
            {
                recurse(recurse, region, right, a.first);
                recurse(recurse, region, right, a.first + 1);
                return;
            }
            if (!b.count)
            {
                recurse(recurse, region, left, b.first);
                recurse(recurse, region, left, b.first + 1);
                return;
            }

            for (size_t i = a.first; i < a.first + a.count; ++i)
                for (size_t j = left == right ? i + 1 : b.first; j < b.first + b.count; ++j)
                {
                    if (!close(triangles[i], triangles[j]))
                        continue;
                    const auto& f = featuresByFace[i];
                    const auto& g = featuresByFace[j];
                    particlesAgainstFace(region, i, j);
                    particlesAgainstFace(region, j, i);
                    for (size_t k = 0; k < f.edgeCount; ++k)
                    {
                        const auto first = f.edges[k];
                        const auto& firstBox = boxes[first];
                        if (!close(firstBox.axes, triangles[j]))
                            continue;
                        const auto& [x, y, length] = edges[first];
                        for (size_t m = 0; m < g.edgeCount; ++m)
                        {
                            const auto second               = g.edges[m];
                            const auto& [z, w, otherLength] = edges[second];
                            if (x == z || x == w || y == z || y == w)
                                continue;
                            const auto& secondBox = boxes[second];
                            if (!close(firstBox.axes, secondBox.axes))
                                continue;
                            bool separated = false;
                            for (size_t axis = 0; axis < std::size(firstBox.low.values); ++axis)
                            {
                                if (firstBox.low.values[axis] >= secondBox.high.values[axis] + diagonalPadding ||
                                    secondBox.low.values[axis] >= firstBox.high.values[axis] + diagonalPadding)
                                {
                                    separated = true;
                                    break;
                                }
                            }
                            if (!separated)
                                testPair(region, {.indices = {x, y, z, w}, .edges = true});
                        }
                    }
                }
        };
        // The root visits left/left, left/right, right/right in that order. Keep
        // their results separate so worker completion order never affects the solver.
        constexpr size_t ParallelTriangleThreshold = 128;
        const auto&      root                      = mesh.nodes.front();
        if (root.count || mesh.triangles.size() < ParallelTriangleThreshold)
            visit(visit, regions.front(), 0, 0);
        else
        {
            // Two model solves can run concurrently, each with its own search workers.
            static thread_local ThreadPool workers(std::min(2u, ThreadPool::defaultThreadCount() / 2));

            const auto       left  = root.first;
            const auto       right = left + 1;
            const std::array branches{std::pair{left, left}, std::pair{left, right}, std::pair{right, right}};
            std::array<std::exception_ptr, branches.size()> errors{};
            workers.parallelFor(branches.size(),
                                [&](uint32_t i)
                                {
                                    try
                                    {
                                        const auto [a, b] = branches[i];
                                        visit(visit, regions[i], a, b);
                                    }
                                    catch (...)
                                    {
                                        errors[i] = std::current_exception();
                                    }
                                });
            for (const auto& error : errors)
                if (error)
                    std::rethrow_exception(error);
        }
        searchPose.assign(points.begin(), points.end());
        searchedThickness = thickness;
    }

    std::span<const uint32_t> ClothLayer::separateFolds(std::span<glm::vec3> points, float friction)
    {
        moved.clear();
        for (const auto& region : regions)
            for (const auto& fold : region.folds)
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
