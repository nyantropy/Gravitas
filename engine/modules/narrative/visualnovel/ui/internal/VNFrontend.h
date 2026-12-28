#pragma once

#include "EcsControllerContext.h"
#include "UiCompositionTypes.h"
#include "UiLayer.h"
#include "UiMountTypes.h"
#include "VNDialogueUiConfig.h"
#include "VNDialogueView.h"

namespace gts::vn
{
    class VNFrontend
    {
        public:
        explicit VNFrontend(VNDialogueUiConfig inConfig);

        int            consumeSelectedChoice(const EcsControllerContext& ctx, bool acceptChoices);
        VNDialogueView view;

        private:
        const VNDialogueUiConfig config;
        UiCompositionId          dialogueCompositionId  = UI_INVALID_COMPOSITION;
        UiLayerId                interactionLayerId     = UI_INVALID_LAYER;
        UiMountId                interactionSlotMountId = UI_INVALID_MOUNT;
        UiLayerId                modalLayerId           = UI_INVALID_LAYER;
        UiMountId                modalSlotMountId       = UI_INVALID_MOUNT;
        bool                     uiBuilt                = false;
    };
} // namespace gts::vn
