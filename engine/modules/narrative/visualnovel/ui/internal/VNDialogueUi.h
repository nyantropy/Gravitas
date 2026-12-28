#pragma once

#include <vector>

#include "UiComposition.h"
#include "UiHandle.h"
#include "UiLayout.h"
#include "UiWidget.h"
#include "VNDialogueUiConfig.h"
#include "VNPresentationState.h"

namespace gts::vn
{
    class VNDialogueUi : public UiComposition
    {
        public:
        explicit VNDialogueUi(VNDialogueUiConfig inConfig);
        // Borrows the owning frontend snapshot; retained UI must be destroyed first.
        // The snapshot is now owned here. Only the configured font must outlive the retained UI.
        VNPresentationState presentation;
        void                build(UiCompositionContext& context) override;
        void                update(UiCompositionContext& context) override;
        void                onEvent(UiCompositionContext& context, UiEvent& event) override;
        void                destroy(UiCompositionContext& context) override;
        int                 consumeClickedChoiceIndex();

        private:
        struct VNDialogueUiHandles
        {
            UiHandle                            root       = UI_INVALID_HANDLE;
            UiHandle                            stageLayer = UI_INVALID_HANDLE;
            gts::ui::UiPanelWidget              backgroundColor;
            gts::ui::UiImageWidget              backgroundImage;
            gts::ui::UiPanelWidget              dimming, fade;
            UiHandle                            spriteLayer = UI_INVALID_HANDLE;
            std::vector<gts::ui::UiImageWidget> spriteImages;

            UiHandle               dialogueLayer = UI_INVALID_HANDLE;
            gts::ui::UiPanelWidget bubble;
            gts::ui::UiLabelWidget speech;
            gts::ui::UiPanelWidget panelShadow;
            gts::ui::UiPanelWidget panel;
            gts::ui::UiPanelWidget nameplate;
            gts::ui::UiLabelWidget speakerText;
            gts::ui::UiLabelWidget bodyText;
            gts::ui::UiPanelWidget continuePanel;
            gts::ui::UiLabelWidget continueIndicator;

            gts::ui::UiStackWidget               choiceLayer;
            std::vector<gts::ui::UiButtonWidget> choiceButtons;
        };

        const VNDialogueUiConfig config;
        VNDialogueUiHandles      handles;
        int                      clickedChoiceIndex = -1;

        static UiLayoutSpec overlaySlotLayout(const VNOverlaySlotLayout& slot);
        static UiLayoutSpec contentSlotLayout(const VNContentSlotLayout& slot);
        static UiLayoutSpec anchored(float x, float y, float width, float height);
        static UiLayoutSpec absolute(float x, float y, float width, float height);
        static void setState(gts::ui::UiWidgetContext& context, UiHandle handle, bool visible, bool interactable);
    };
} // namespace gts::vn
