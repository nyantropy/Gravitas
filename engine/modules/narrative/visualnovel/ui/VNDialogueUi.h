#pragma once

#include <string>
#include <vector>

#include "BitmapFont.h"
#include "UiEvent.h"
#include "UiComposition.h"
#include "UiInteraction.h"
#include "UiHandle.h"
#include "UiLayout.h"
#include "UiWidget.h"
#include "UiTypes.h"
#include "VNPresentationProfile.h"
#include "VNTypes.h"

class UiSystem;

namespace gts::vn
{
    class VNRuntime;
    class VNStage;

    struct VNDialogueUiConfig
    {
        BitmapFont*           font               = nullptr;
        UiColor               dimColor           = {0.0f, 0.0f, 0.0f, 1.0f};
        VNPresentationProfile profile            = defaultVNPresentationProfile();
        bool                  showContinuePrompt = true;
        std::string           continueCaption    = "Continue";
        std::string           unboundCaption     = "UNBOUND";
    };

    struct VNContinuePromptState
    {
        bool        available = false;
        std::string bindingLabel;
    };

    struct VNDialogueUiHandles
    {
        UiHandle                            root       = UI_INVALID_HANDLE;
        UiHandle                            stageLayer = UI_INVALID_HANDLE;
        gts::ui::UiPanelWidget              backgroundColor;
        gts::ui::UiImageWidget              backgroundImage;
        gts::ui::UiPanelWidget              dimming;
        UiHandle                            spriteLayer = UI_INVALID_HANDLE;
        std::vector<gts::ui::UiImageWidget> spriteImages;

        UiHandle               dialogueLayer = UI_INVALID_HANDLE;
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

    class VNDialogueUi
    {
        public:
        static VNDialogueUiHandles build(UiCompositionContext& context, const VNDialogueUiConfig& config);

        static VNDialogueUiHandles build(UiSystem& ui, const VNDialogueUiConfig& config);

        static VNDialogueUiHandles build(UiSystem& ui, UiHandle parent, const VNDialogueUiConfig& config);

        static void destroy(UiCompositionContext& context, VNDialogueUiHandles& handles);

        static void destroy(UiSystem& ui, VNDialogueUiHandles& handles);

        static void sync(UiCompositionContext&        context,
                         VNDialogueUiHandles&         handles,
                         const VNDialogueUiConfig&    config,
                         const VNRuntime&             runtime,
                         const VNContinuePromptState& continuePrompt = {});

        static void sync(UiSystem&                    ui,
                         VNDialogueUiHandles&         handles,
                         const VNDialogueUiConfig&    config,
                         const VNRuntime&             runtime,
                         const VNContinuePromptState& continuePrompt = {});

        static int choiceIndexFromInteraction(const VNDialogueUiHandles& handles,
                                              const UiInteractionResult& interaction);

        static int choiceIndexFromEvent(const VNDialogueUiHandles& handles, const UiEvent& event);

        static int handleChoiceEvent(UiCompositionContext& context, VNDialogueUiHandles& handles, UiEvent& event);

        static int handleChoiceEvent(UiSystem& ui, VNDialogueUiHandles& handles, UiEvent& event);

        private:
        static void installTheme(UiSystem& ui, UiSurfaceId surface, const VNPresentationProfile& profile);

        static VNDialogueUiHandles
        build(gts::ui::UiWidgetContext& widgetContext, UiHandle parent, const VNDialogueUiConfig& config);

        static void destroy(UiSystem& ui, UiSurfaceId surface, VNDialogueUiHandles& handles);

        static void sync(UiSystem&                    ui,
                         UiSurfaceId                  surface,
                         VNDialogueUiHandles&         handles,
                         const VNDialogueUiConfig&    config,
                         const VNRuntime&             runtime,
                         const VNContinuePromptState& continuePrompt);

        static int
        handleChoiceEvent(gts::ui::UiWidgetContext& widgetContext, VNDialogueUiHandles& handles, UiEvent& event);

        static bool eventTargetsHandle(const UiEvent& event, UiHandle handle);

        static UiLayoutSpec overlaySlotLayout(const VNOverlaySlotLayout& slot);

        static UiLayoutSpec choiceLayerLayout(const VNChoiceStackLayout& stack);

        static UiLayoutSpec contentSlotLayout(const VNContentSlotLayout& slot);

        static UiLayoutSpec shadowLayout(gts::ui::UiWidgetContext& context);

        static UiLayoutSpec choiceButtonLayout(gts::ui::UiWidgetContext& context);

        static UiLayoutSpec choiceLabelLayout(gts::ui::UiWidgetContext& context);

        static UiLayoutSpec anchored(float x, float y, float width, float height);

        static UiLayoutSpec absolute(float x, float y, float width, float height);

        static void makeOverlayContent(gts::ui::UiWidgetContext& context, UiHandle handle);

        static void setState(gts::ui::UiWidgetContext& context, UiHandle handle, bool visible, bool interactable);

        static void
        syncBackground(gts::ui::UiWidgetContext& context, const VNDialogueUiHandles& handles, const VNStage& stage);

        static void syncDimming(gts::ui::UiWidgetContext&  context,
                                const VNDialogueUiHandles& handles,
                                const VNDialogueUiConfig&  config,
                                const VNStage&             stage);

        static void
        syncSprites(gts::ui::UiWidgetContext& context, const VNDialogueUiHandles& handles, const VNStage& stage);

        static void syncDialogue(gts::ui::UiWidgetContext&    context,
                                 VNDialogueUiHandles&         handles,
                                 const VNDialogueState&       dialogue,
                                 const VNDialogueUiConfig&    config,
                                 const VNContinuePromptState& continuePrompt);
    };
} // namespace gts::vn
