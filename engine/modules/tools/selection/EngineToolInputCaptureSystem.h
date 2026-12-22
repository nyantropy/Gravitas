#pragma once
#include "EngineToolInputCaptureComponent.h"
class ECSWorld;
struct EcsControllerContext;
struct UiDispatchResult;
namespace gts::tools
{
    class EngineToolInputCaptureSystem
    {
        public:
        void clear(ECSWorld& world);

        EngineToolInputCaptureComponent
        update(const EcsControllerContext& ctx, const UiDispatchResult& dispatch, bool worldActive);

        private:
        static EngineToolInputCaptureComponent& ensure(ECSWorld& world);

        bool   toolUiPressed  = false;
        bool   pointerReady   = false;
        double previousMouseX = 0.0;
        double previousMouseY = 0.0;
    };
} // namespace gts::tools
