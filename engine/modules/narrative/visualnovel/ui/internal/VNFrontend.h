#pragma once

#include "EcsControllerContext.hpp"
#include "UiCompositionTypes.h"
#include "UiLayer.h"
#include "UiLayout.h"
#include "UiMountTypes.h"
#include "VNDialogueUiConfig.h"
#include "VNPresentationState.h"

class ECSWorld;
class UiSystem;

namespace gts::vn
{
    class VNDialogueComposition;

    class VNFrontend
    {
        public:
        explicit VNFrontend(VNDialogueUiConfig inConfig);

        int  consumeSelectedChoice(const EcsControllerContext& ctx, bool acceptChoices);
        void present(const EcsControllerContext& ctx, VNPresentationState inPresentation);

        private:
        VNDialogueUiConfig  config;
        VNPresentationState presentation;
        UiCompositionId     dialogueCompositionId  = UI_INVALID_COMPOSITION;
        UiLayerId           interactionLayerId     = UI_INVALID_LAYER;
        UiMountId           interactionSlotMountId = UI_INVALID_MOUNT;
        UiLayerId           modalLayerId           = UI_INVALID_LAYER;
        UiMountId           modalSlotMountId       = UI_INVALID_MOUNT;
        bool                uiBuilt                = false;

        void                   mountIfNeeded(ECSWorld& world, UiSystem* ui);
        VNDialogueComposition* dialogueComposition(UiSystem* ui) const;
        static UiLayoutSpec    slotLayout(const VNOverlaySlotLayout& slot);
        void                   writeFrontendState(ECSWorld& world, UiSystem* ui) const;
    };
} // namespace gts::vn
