#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "ColliderShape.h"
#include "GlmConfig.h"
#include "PhysicsDiagnostics.h"

namespace gts::debugdraw
{
    class DebugDrawQueueComponent;
}

namespace gts::tools
{
    class ColliderGuides
    {
        public:
        void draw(debugdraw::DebugDrawQueueComponent&     queue,
                  std::span<const physics::ColliderShape> shapes,
                  const glm::mat4&                        placement,
                  float                                   thickness,
                  uint32_t                                highlight);

        private:
        std::vector<physics::ColliderLine> lines;
    };
} // namespace gts::tools
