#pragma once

#include "DebugDrawQueueComponent.h"
#include <array>
#include <cstddef>

class ECSWorld;
struct BoundsComponent;

namespace gts::debugdraw
{
    DebugDrawQueueComponent& ensureQueue(ECSWorld& world);
    void                     line(DebugDrawQueueComponent& queue,
                                  const glm::vec3&         start,
                                  const glm::vec3&         end,
                                  DebugDrawColor           color,
                                  float                    thickness);
    size_t                   buildBoundsLines(const glm::mat4&               model,
                                              const BoundsComponent&         localBounds,
                                              DebugDrawColor                 color,
                                              float                          thickness,
                                              std::array<DebugDrawLine, 12>& outLines);
    void                     bounds(DebugDrawQueueComponent& queue,
                                    const glm::mat4&         model,
                                    const BoundsComponent&   localBounds,
                                    DebugDrawColor           color,
                                    float                    thickness);
} // namespace gts::debugdraw
