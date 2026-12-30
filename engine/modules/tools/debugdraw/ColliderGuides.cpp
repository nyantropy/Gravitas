#include "ColliderGuides.h"

#include <cstddef>
#include <variant>
#include "TriangleMesh.h"

#include "DebugDrawBatchPrimitives.h"
#include "DebugDrawPrimitives.h"

namespace gts::tools
{
    void ColliderGuides::draw(debugdraw::DebugDrawQueueComponent&     queue,
                              std::span<const physics::ColliderShape> shapes,
                              const glm::mat4&                        placement,
                              float                                   thickness,
                              uint32_t                                highlight,
                              debugdraw::ColliderFilter               filter)
    {
        using debugdraw::DebugDrawColor;
        for (std::size_t i = 0; i < shapes.size(); ++i)
        {
            const auto& shape    = shapes[i];
            if (!filter.shows(shape))
                continue;
            const bool  selected = highlight == i + 1;
            const auto  roleColor =
                shape.role == physics::ColliderRole::Trigger ? DebugDrawColor::Orange : DebugDrawColor::Cyan;
            const auto  color = selected ? DebugDrawColor::Yellow : roleColor;
            const float width = selected ? thickness * 1.65f : thickness;
            if (std::holds_alternative<physics::TriangleMesh>(shape.geometry))
            {
                // Slots follow submission order. Shape equality includes immutable mesh identity,
                // so a terrain refit, replacement or reordered submission invalidates this slot.
                if (usedMeshes == meshes.size())
                    meshes.emplace_back();
                auto& cached = meshes[usedMeshes++];
                if (cached.shape != shape || cached.placement != placement || cached.lines.empty() ||
                    cached.lines.front().color != color || cached.lines.front().thickness != width)
                {
                    lines.clear();
                    physics::appendColliderOutline(shape, placement, lines);
                    cached.lines.clear();
                    cached.lines.reserve(lines.size());
                    for (const auto& line : lines)
                        cached.lines.push_back({line.start, line.end, color, width});
                    cached.shape     = shape;
                    cached.placement = placement;
                    cached.signature = debugdraw::debugDrawHashLines(cached.lines);
                }
                queue.appendCachedLines(color, cached.lines, cached.signature);
                continue;
            }

            lines.clear();
            physics::appendColliderOutline(shape, placement, lines);
            for (const auto& line : lines)
                debugdraw::line(queue, line.start, line.end, color, width);
        }
    }

    void ColliderGuides::finishFrame()
    {
        meshes.resize(usedMeshes);
        usedMeshes = 0;
    }
} // namespace gts::tools
