#include "DebugDrawBatchPrimitives.h"
#include "BoundsComponent.h"
#include "ECSWorld.h"
#include <algorithm>
namespace gts::debugdraw
{
    namespace
    {
        glm::vec3 transformPoint(const glm::mat4& matrix, const glm::vec3& point)
        {
            return glm::vec3(matrix * glm::vec4(point, 1.0f));
        }
    } // namespace
    DebugDrawQueueComponent& ensureQueue(ECSWorld& world)
    {
        if (!world.hasAny<DebugDrawQueueComponent>())
            return world.createSingleton<DebugDrawQueueComponent>();
        return world.getSingleton<DebugDrawQueueComponent>();
    }
    void line(DebugDrawQueueComponent& queue,
              const glm::vec3&         start,
              const glm::vec3&         end,
              DebugDrawColor           color,
              float                    thickness)
    {
        const glm::vec3 delta = end - start;
        if (glm::dot(delta, delta) <= 0.00000001f)
            return;

        queue.pushLine({start, end, color, std::max(0.001f, thickness)});
    }
    size_t buildBoundsLines(const glm::mat4&               model,
                            const BoundsComponent&         localBounds,
                            DebugDrawColor                 color,
                            float                          thickness,
                            std::array<DebugDrawLine, 12>& outLines)
    {
        const glm::vec3                              min     = localBounds.min;
        const glm::vec3                              max     = localBounds.max;
        const std::array<glm::vec3, 8>               corners = {transformPoint(model, {min.x, min.y, min.z}),
                                                                transformPoint(model, {max.x, min.y, min.z}),
                                                                transformPoint(model, {max.x, max.y, min.z}),
                                                                transformPoint(model, {min.x, max.y, min.z}),
                                                                transformPoint(model, {min.x, min.y, max.z}),
                                                                transformPoint(model, {max.x, min.y, max.z}),
                                                                transformPoint(model, {max.x, max.y, max.z}),
                                                                transformPoint(model, {min.x, max.y, max.z})};
        constexpr std::array<std::array<int, 2>, 12> edges{{{{0, 1}},
                                                            {{1, 2}},
                                                            {{2, 3}},
                                                            {{3, 0}},
                                                            {{4, 5}},
                                                            {{5, 6}},
                                                            {{6, 7}},
                                                            {{7, 4}},
                                                            {{0, 4}},
                                                            {{1, 5}},
                                                            {{2, 6}},
                                                            {{3, 7}}}};

        size_t      count         = 0;
        const float safeThickness = std::max(0.001f, thickness);
        for (const auto& edge : edges)
        {
            const glm::vec3& start = corners[static_cast<size_t>(edge[0])];
            const glm::vec3& end   = corners[static_cast<size_t>(edge[1])];
            const glm::vec3  delta = end - start;
            if (glm::dot(delta, delta) <= 0.00000001f)
                continue;

            outLines[count++] = {start, end, color, safeThickness};
        }

        return count;
    }
    void bounds(DebugDrawQueueComponent& queue,
                const glm::mat4&         model,
                const BoundsComponent&   localBounds,
                DebugDrawColor           color,
                float                    thickness)
    {
        std::array<DebugDrawLine, 12> lines{};
        const size_t                  lineCount = buildBoundsLines(model, localBounds, color, thickness, lines);
        queue.appendLines(color, std::span<const DebugDrawLine>(lines.data(), lineCount));
    }
} // namespace gts::debugdraw
