#include "PhysicsDiagnostics.h"

#include <algorithm>
#include <cstdint>
#include <utility>
#include <cmath>
#include <numbers>
#include <variant>

#include "PhysicsWorld.h"
#include "TriangleMeshData.h"
#include "ResolvedColliderShape.h"

namespace gts::physics
{
    void appendColliderOutline(const ColliderShape& shape, const glm::mat4& world, std::vector<ColliderLine>& lines)
    {
        const ResolvedColliderShape resolved(shape, world);
        const auto                  line = [&](const glm::dvec3& start, const glm::dvec3& end)
        {
            lines.push_back({glm::vec3(start), glm::vec3(end)});
        };
        if (const auto* mesh = std::get_if<MeshPlacement>(&resolved.geometry))
        {
            // Adjacent faces share an undirected edge, including the diagonals on terrain.
            std::vector<std::pair<uint32_t, uint32_t>> edges;
            edges.reserve(mesh->data->triangles.size() * 3);
            for (const auto& face : mesh->data->triangles)
                for (int i = 0; i < 3; ++i)
                    edges.push_back(std::minmax(face[i], face[(i + 1) % 3]));
            std::ranges::sort(edges);
            edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
            lines.reserve(lines.size() + edges.size());
            for (const auto& [a, b] : edges)
                line(mesh->vertex(a), mesh->vertex(b));
            return;
        }
        if (const auto* box = std::get_if<OrientedBox>(&resolved.geometry))
        {
            for (int axis = 0; axis < 3; ++axis)
            {
                const int  u    = (axis + 1) % 3;
                const int  v    = (axis + 2) % 3;
                const auto edge = box->axes[axis] * box->halfSize[axis];
                for (const double x : {-box->halfSize[u], box->halfSize[u]})
                {
                    for (const double y : {-box->halfSize[v], box->halfSize[v]})
                    {
                        const auto middle = resolved.center + x * box->axes[u] + y * box->axes[v];
                        line(middle - edge, middle + edge);
                    }
                }
            }
            return;
        }

        const auto&   segment         = std::get<RoundedSegment>(resolved.geometry);
        constexpr int segmentsPerRing = 12;
        const auto    arc = [&](const glm::dvec3& center, const glm::dvec3& u, const glm::dvec3& v, int count)
        {
            auto previous = center + segment.radius * u;
            for (int i = 1; i <= count; ++i)
            {
                const double angle = (2.0 * std::numbers::pi / segmentsPerRing) * i;
                const auto   next  = center + segment.radius * (std::cos(angle) * u + std::sin(angle) * v);
                line(previous, next);
                previous = next;
            }
        };
        const glm::dvec3 x(1, 0, 0), y(0, 1, 0), z(0, 0, 1);
        if (segment.halfAxis == glm::dvec3(0))
        {
            arc(resolved.center, x, y, segmentsPerRing);
            arc(resolved.center, x, z, segmentsPerRing);
            arc(resolved.center, y, z, segmentsPerRing);
            return;
        }

        const auto axis = glm::normalize(segment.halfAxis);
        const auto u    = glm::normalize(glm::cross(axis, std::abs(axis.y) < 0.9 ? y : x));
        const auto v    = glm::cross(axis, u);
        for (const double sign : {-1.0, 1.0})
        {
            const auto center = resolved.center + sign * segment.halfAxis;
            arc(center, u, v, segmentsPerRing);
            arc(center, u, sign * axis, segmentsPerRing / 2);
            arc(center, v, sign * axis, segmentsPerRing / 2);
        }
        for (const auto& radial : {u, -u, v, -v})
        {
            const auto center = resolved.center + segment.radius * radial;
            line(center - segment.halfAxis, center + segment.halfAxis);
        }
    }

    void recordPhysicsDebugProfile(IGtsPhysicsModule& physics,
                                   std::size_t        colliderCount,
                                   std::size_t        segmentCount,
                                   double             debugRenderMs)
    {
        auto* world = dynamic_cast<PhysicsWorld*>(&physics);
        if (world == nullptr)
            return;

        ++world->profileStats.debugUpdates;
        world->profileStats.debugColliderCount = colliderCount;
        world->profileStats.debugSegmentCount  = segmentCount;
        world->profileStats.debugRenderMs      = debugRenderMs;
    }
} // namespace gts::physics
