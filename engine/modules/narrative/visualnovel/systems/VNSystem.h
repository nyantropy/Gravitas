#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "ECSControllerSystem.hpp"
#include "VNDialogueUiConfig.h"
#include "VNExecutionInputs.h"
#include "VNRuntime.h"
#include "VNTypes.h"

class ECSWorld;

namespace gts::dialogue
{
    class DialogueRuntime;
}

namespace gts::vn
{
    class VNFrontend;
    struct VNExternalPresentationComponent;

    struct VNSystemConfig
    {
        VNRuntimeConfig    runtime;
        VNDialogueUiConfig ui;
    };

    class VNSystem : public ECSControllerSystem
    {
        public:
        explicit VNSystem(VNExecutionInputs inExecution, VNSystemConfig inConfig = {});

        ~VNSystem() override;

        VNRuntime& getRuntime();

        const VNRuntime& getRuntime() const;

        void start(const VNScript& script);

        void start(VNScript&& script);

        void update(const EcsControllerContext& ctx) override;

        private:
        VNExecutionInputs           execution;
        VNRuntime                   runtime;
        std::unique_ptr<VNFrontend> frontend;
        bool                        renderPassVisibilityOverridden = false;
        bool                        executionProfilePushed         = false;
        std::string                 activeExecutionProfileId;
        uint64_t                    lastExternalPresentationRevision = 0;

        static bool dialogueActive(ECSWorld& world);

        void presentFrontend(const EcsControllerContext& ctx, bool continuationAvailable);

        bool continuePressed(const EcsControllerContext& ctx) const;

        void updateDialoguePresentation(const EcsControllerContext& ctx);

        static bool interactionSessionActive(ECSWorld& world);

        void updateInteractionPresentation(const EcsControllerContext& ctx);

        void presentDialogueRuntime(const gts::dialogue::DialogueRuntime& dialogueRuntime);

        bool applyExternalPresentation(ECSWorld& world);

        static bool isFullscreenPresentation(const VNExternalPresentationComponent& presentation);

        void writeRenderPassVisibility(ECSWorld& world, const VNExternalPresentationComponent& presentation);

        void resetRenderPassVisibilityIfNeeded(ECSWorld& world);

        void applyDialogueExecutionProfile(ECSWorld& world, bool fullscreenPresentation);

        void resetDialogueExecutionProfileIfNeeded(ECSWorld& world);

        void writePlaybackState(ECSWorld& world) const;
    };
} // namespace gts::vn
