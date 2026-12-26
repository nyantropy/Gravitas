#include "ColliderGuides.h"

#include <cstddef>

#include "DebugDrawBatchPrimitives.h"
#include "DebugDrawPrimitives.h"

namespace gts::tools
{
    void ColliderGuides::draw(debugdraw::DebugDrawQueueComponent&     queue,
                              std::span<const physics::ColliderShape> shapes,
                              const glm::mat4&                        placement,
                              float                                   thickness,
                              uint32_t                                highlight)
    {
        using debugdraw::DebugDrawColor;
        for (std::size_t i = 0; i < shapes.size(); ++i)
        {
            const auto& shape    = shapes[i];
            const bool  selected = highlight == i + 1;
            const auto  roleColor =
                shape.role == physics::ColliderRole::Trigger ? DebugDrawColor::Orange : DebugDrawColor::Cyan;
            const auto  color = selected ? DebugDrawColor::Yellow : roleColor;
            const float width = selected ? thickness * 1.65f : thickness;
            lines.clear();
            physics::appendColliderOutline(shape, placement, lines);
            for (const auto& line : lines)
                debugdraw::line(queue, line.start, line.end, color, width);
        }
    }
} // namespace gts::tools
