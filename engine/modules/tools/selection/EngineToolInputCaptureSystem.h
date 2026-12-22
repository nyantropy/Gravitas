#pragma once
class ECSWorld;
struct EcsControllerContext;
namespace gts::tools
{
    struct EngineToolInputCaptureComponent;
}

namespace gts::tools
{
    class EngineToolInputCaptureSystem
    {
        public:
        static constexpr const char* ContextName  = "engine.tools";
        static constexpr const char* SelectAction = "engine.tools_select";
        static constexpr const char* OrbitAction  = "engine.tool_camera_look";
        static constexpr const char* PanAction    = "engine.tool_viewport_pan";

        void clear(ECSWorld& world);

        const EngineToolInputCaptureComponent& update(ECSWorld& world, const EcsControllerContext& ctx);

        static const EngineToolInputCaptureComponent* current(ECSWorld& world);

        private:
        static EngineToolInputCaptureComponent& ensure(ECSWorld& world);

        bool   pointerReady   = false;
        double previousMouseX = 0.0;
        double previousMouseY = 0.0;
    };
} // namespace gts::tools
