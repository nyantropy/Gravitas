#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "ColliderShape.h"
#include "GlmConfig.h"
#include "PhysicsDiagnostics.h"

#include "DebugDrawQueueComponent.h"
#include "DebugDrawSettingsComponent.h"

namespace gts::tools
{
    class ColliderGuides
    {
        public:
        void draw(debugdraw::DebugDrawQueueComponent&     queue,
                  std::span<const physics::ColliderShape> shapes,
                  const glm::mat4&                        placement,
                  float                                   thickness,
                  uint32_t                                highlight,
                  debugdraw::ColliderFilter               filter);

        void finishFrame();

        private:
        struct MeshOutline
        {
            physics::ColliderShape                shape;
            glm::mat4                             placement{1};
            std::vector<debugdraw::DebugDrawLine> lines;
            std::size_t                           signature = 0;
        };
        std::vector<MeshOutline>           meshes;
        std::size_t                        usedMeshes = 0;
        std::vector<physics::ColliderLine> lines;
    };
} // namespace gts::tools
