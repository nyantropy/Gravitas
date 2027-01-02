#pragma once
#include "ECSControllerSystem.h"
#include "EngineToolSelectionHelpers.h"
#include "GlmConfig.h"

namespace gts::tools
{
    class EngineToolWorldPickerSystem : public ECSControllerSystem
    {
        public:
        void update(const EcsControllerContext& ctx) override;

        private:
        glm::vec2 cachedLimits{};
        bool      cacheValid           = false;
        float     cachedPointerX       = 0.0f;
        float     cachedPointerY       = 0.0f;
        glm::mat4 cachedViewProjMatrix = glm::mat4(1.0f);
        Entity    cachedHoveredEntity{InvalidToolEntityId};
    };
} // namespace gts::tools
