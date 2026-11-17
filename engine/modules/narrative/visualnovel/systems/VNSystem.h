#pragma once

#include <cstdint>
#include <string>

#include "ECSControllerSystem.hpp"
#include "UiCompositionTypes.h"
#include "UiLayer.h"
#include "UiLayout.h"
#include "UiMountTypes.h"
#include "VNDialogueUi.h"
#include "VNExecutionInputs.h"
#include "VNRuntime.h"
#include "VNTypes.h"

class ECSWorld;
class UiSystem;

namespace gts::dialogue
{
    class DialogueRuntime;
}

namespace gts::vn
{
    class VNDialogueComposition;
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

        VNRuntime& getRuntime();

        const VNRuntime& getRuntime() const;

        void start(const VNScript& script);

        void start(VNScript&& script);

        void update(const EcsControllerContext& ctx) override;

        private:
        VNExecutionInputs     execution;
        VNSystemConfig        config;
        VNRuntime             runtime;
        VNContinuePromptState continuePrompt;
        UiCompositionId       dialogueCompositionId          = UI_INVALID_COMPOSITION;
        UiLayerId             interactionLayerId             = UI_INVALID_LAYER;
        UiMountId             interactionSlotMountId         = UI_INVALID_MOUNT;
        UiLayerId             modalLayerId                   = UI_INVALID_LAYER;
        UiMountId             modalSlotMountId               = UI_INVALID_MOUNT;
        bool                  uiBuilt                        = false;
        bool                  renderPassVisibilityOverridden = false;
        bool                  executionProfilePushed         = false;
        std::string           activeExecutionProfileId;
        uint64_t              lastExternalPresentationRevision = 0;

        static bool dialogueActive(ECSWorld& world);

        void buildUiIfNeeded(ECSWorld& world, UiSystem* ui);

        VNDialogueComposition* dialogueComposition(UiSystem* ui) const;

        static UiLayoutSpec slotLayout(const VNOverlaySlotLayout& slot);

        void syncUi(const EcsControllerContext& ctx, bool continuationAvailable);

        void writeFrontendState(ECSWorld& world, UiSystem* ui) const;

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
