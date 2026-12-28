#pragma once
#include "ToolExecutionInputs.h"

#include <cstdint>
#include <memory>

#include "IEngineModule.h"

struct EcsControllerContext;
class UiSystem;
class ECSWorld;

namespace gts::tools
{
    struct ToolStartupOptions;

    // Engine-owned tooling runner that keeps editor state outside individual scenes.
    class EngineToolRuntime : public IEngineModule
    {
        public:
        explicit EngineToolRuntime(ToolExecutionInputs execution);
        ~EngineToolRuntime() override;

        const char* name() const override;
        void        registerInputBindings(InputBindingRegistry& input) override;
        void        beforeSceneLoad(GtsScene&, EcsControllerContext&) override;
        void        prepare(const EcsControllerContext& ctx);
        bool        runsScene(const ECSWorld& world) const;
        bool        updateExclusiveFrame(UiSystem& ui, float dt);
        bool        applyCommands(const EcsControllerContext& ctx);
        void        updateBeforeScene(const EcsControllerContext& ctx, bool runScene);
        void        updateAfterScene(const EcsControllerContext& ctx);
        uint32_t    controllerSystemCount() const;
        void        shutdown();
        void        setStartupOptions(ToolStartupOptions options);

        private:
        class Impl;
        std::unique_ptr<Impl> impl;
    };
} // namespace gts::tools
