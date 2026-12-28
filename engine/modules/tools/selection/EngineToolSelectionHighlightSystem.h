#pragma once

#include "ECSControllerSystem.h"

namespace gts::tools
{
    class EngineToolSelectionHighlightSystem : public ECSControllerSystem
    {
        public:
        void update(const EcsControllerContext& ctx) override;
    };
} // namespace gts::tools
