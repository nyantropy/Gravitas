#pragma once
#include <cstdint>
#include <vector>
#include "ECSControllerSystem.h"
#include "GlmConfig.h"
class ECSWorld;
struct GtsStaticVertex;
namespace gts::tools
{
    struct EngineToolSelectionHighlightComponent;
}

namespace gts::tools
{
    class EngineToolSelectionHighlightSystem : public ECSControllerSystem
    {
        public:
        void update(const EcsControllerContext& ctx) override;

        private:
        static void destroyHighlight(ECSWorld& world, EngineToolSelectionHighlightComponent& highlight);

        static void addBox(std::vector<GtsStaticVertex>& vertices,
                           std::vector<uint32_t>&        indices,
                           const glm::vec3&              min,
                           const glm::vec3&              max);
    };
} // namespace gts::tools
