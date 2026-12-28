#include "VNDialogueUi.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "UiNode.h"
#include "UiSystem.h"
#include "UiTheme.h"
#include "UiTypes.h"

namespace gts::vn
{
    VNDialogueUi::VNDialogueUi(VNDialogueUiConfig inConfig) : config(std::move(inConfig)) {}

    void VNDialogueUi::build(UiCompositionContext& context)
    {
        context.ui.setTheme(context.surface,
                            vnThemeFromPresentationProfile(config.profile, context.ui.theme(context.surface)));
        gts::ui::UiWidgetContext     widgetContext(context);
        const VNPresentationProfile& profile = config.profile;
        const auto&                  layout  = profile.interactionLayout;

        handles.root = widgetContext.ui.createNode(widgetContext.surface, UiNodeType::Container, context.root);
        UiLayoutSpec rootLayout = gts::ui::fillLayout();
        rootLayout.layoutMode   = UiLayoutMode::Overlay;
        widgetContext.ui.setLayout(widgetContext.surface, handles.root, rootLayout);
        setState(widgetContext, handles.root, false, false);

        handles.stageLayer = widgetContext.ui.createNode(widgetContext.surface, UiNodeType::Container, handles.root);
        UiLayoutSpec stageLayout = gts::ui::fillLayout();
        stageLayout.layoutMode   = UiLayoutMode::Overlay;
        widgetContext.ui.setLayout(widgetContext.surface, handles.stageLayer, stageLayout);
        setState(widgetContext, handles.stageLayer, true, false);

        gts::ui::UiPanelDesc backgroundDesc;
        backgroundDesc.layout     = gts::ui::fillLayout();
        backgroundDesc.styleClass = VNThemeClass::StageBackground;
        backgroundDesc.visible    = false;
        handles.backgroundColor.build(widgetContext, handles.stageLayer, backgroundDesc);

        gts::ui::UiImageDesc backgroundImageDesc;
        backgroundImageDesc.layout  = gts::ui::fillLayout();
        backgroundImageDesc.visible = false;
        handles.backgroundImage.build(widgetContext, handles.stageLayer, backgroundImageDesc);

        gts::ui::UiPanelDesc dimmingDesc;
        dimmingDesc.layout     = gts::ui::fillLayout();
        dimmingDesc.styleClass = VNThemeClass::StageDimming;
        dimmingDesc.visible    = false;
        handles.dimming.build(widgetContext, handles.stageLayer, dimmingDesc);

        handles.spriteLayer =
            widgetContext.ui.createNode(widgetContext.surface, UiNodeType::Container, handles.stageLayer);
        widgetContext.ui.setLayout(widgetContext.surface, handles.spriteLayer, gts::ui::fillLayout());
        setState(widgetContext, handles.spriteLayer, true, false);

        handles.spriteImages.resize(layout.maxSprites);
        for (gts::ui::UiImageWidget& sprite : handles.spriteImages)
        {
            gts::ui::UiImageDesc spriteDesc;
            spriteDesc.layout  = absolute(0.0f, 0.0f, 0.0f, 0.0f);
            spriteDesc.visible = false;
            sprite.build(widgetContext, handles.spriteLayer, spriteDesc);
        }

        handles.dialogueLayer = widgetContext.ui.createNode(widgetContext.surface, UiNodeType::Container, handles.root);
        UiLayoutSpec dialogueLayout = overlaySlotLayout(layout.dialoguePanel);
        dialogueLayout.layoutMode   = UiLayoutMode::Overlay;
        widgetContext.ui.setLayout(widgetContext.surface, handles.dialogueLayer, dialogueLayout);
        setState(widgetContext, handles.dialogueLayer, false, false);

        gts::ui::UiPanelDesc shadowDesc;
        const UiTheme*       theme = widgetContext.ui.theme(widgetContext.surface);
        const float  offsetX = theme == nullptr ? 0.010f : theme->metricOr(VNThemeMetric::PanelShadowOffsetX, 0.010f);
        const float  offsetY = theme == nullptr ? 0.030f : theme->metricOr(VNThemeMetric::PanelShadowOffsetY, 0.030f);
        UiLayoutSpec shadowLayout = gts::ui::fillLayout();
        shadowLayout.margin       = {offsetX, offsetY, -offsetX, -offsetY};
        shadowDesc.layout         = shadowLayout;
        shadowDesc.styleClass     = VNThemeClass::DialoguePanelShadow;
        shadowDesc.visible        = false;
        handles.panelShadow.build(widgetContext, handles.dialogueLayer, shadowDesc);

        gts::ui::UiPanelDesc panelDesc;
        panelDesc.layout     = gts::ui::fillLayout();
        panelDesc.styleClass = VNThemeClass::DialoguePanel;
        panelDesc.visible    = false;
        handles.panel.build(widgetContext, handles.dialogueLayer, panelDesc);

        gts::ui::UiPanelDesc nameplateDesc;
        nameplateDesc.layout     = overlaySlotLayout(layout.nameplateSlot);
        nameplateDesc.styleClass = VNThemeClass::DialogueNameplate;
        nameplateDesc.visible    = false;
        handles.nameplate.build(widgetContext, handles.dialogueLayer, nameplateDesc);

        gts::ui::UiLabelDesc speakerDesc;
        speakerDesc.layout          = contentSlotLayout(layout.speakerTextSlot);
        speakerDesc.font            = config.font;
        speakerDesc.styleClass      = VNThemeClass::SpeakerText;
        speakerDesc.horizontalAlign = UiHorizontalAlign::Left;
        speakerDesc.verticalAlign   = UiVerticalAlign::Middle;
        speakerDesc.visible         = false;
        handles.speakerText.build(widgetContext, handles.nameplate.content(), speakerDesc);

        gts::ui::UiLabelDesc bodyDesc;
        bodyDesc.layout     = contentSlotLayout(layout.bodyTextSlot);
        bodyDesc.font       = config.font;
        bodyDesc.styleClass = VNThemeClass::BodyText;
        bodyDesc.wrapMode   = UiTextWrapMode::Word;
        bodyDesc.maxLines   = 4;
        bodyDesc.visible    = false;
        handles.bodyText.build(widgetContext, handles.panel.content(), bodyDesc);

        gts::ui::UiPanelDesc bubble;
        bubble.styleClass.clear();
        bubble.layout  = overlaySlotLayout(vnOverlaySlot(
            vnPercent(.41f), vnPercent(.14f), UiLayoutAlignment::Center, UiLayoutAlignment::Start, {0, .17f, 0, 0}));
        bubble.visible = false;
        handles.bubble.build(widgetContext, handles.root, bubble);
        context.ui.setPayload(context.surface,
                              handles.bubble.root(),
                              UiRectData{.color           = {.03f, .036f, .048f, .88f},
                                         .borderColor     = {.8f, .83f, .92f, .33f},
                                         .borderThickness = 1,
                                         .cornerRadius    = 14,
                                         .usePixelMetrics = true});
        bodyDesc.layout          = anchored(.05f, .06f, .9f, .88f);
        bodyDesc.horizontalAlign = UiHorizontalAlign::Center;
        bodyDesc.verticalAlign   = UiVerticalAlign::Middle;
        bodyDesc.visible         = true;
        handles.speech.build(widgetContext, handles.bubble.content(), bodyDesc);

        gts::ui::UiPanelDesc continuePanelDesc;
        continuePanelDesc.layout     = overlaySlotLayout(layout.continuePromptSlot);
        continuePanelDesc.styleClass = VNThemeClass::ContinuePanel;
        continuePanelDesc.visible    = false;
        handles.continuePanel.build(widgetContext, handles.dialogueLayer, continuePanelDesc);
        // Measure the prompt from its label. The dialogue and nameplate use canvas anchors for their text insets.
        const UiHandle promptContent = handles.continuePanel.content();
        if (const UiNode* node = context.ui.findNode(context.surface, promptContent))
        {
            UiLayoutSpec promptLayout = node->layout;
            promptLayout.layoutMode   = UiLayoutMode::Overlay;
            context.ui.setLayout(context.surface, promptContent, promptLayout);
        }

        gts::ui::UiLabelDesc continueDesc;
        continueDesc.layout          = gts::ui::fillLayout();
        continueDesc.font            = config.font;
        continueDesc.styleClass      = VNThemeClass::ContinueText;
        continueDesc.horizontalAlign = UiHorizontalAlign::Center;
        continueDesc.verticalAlign   = UiVerticalAlign::Middle;
        continueDesc.visible         = false;
        handles.continueIndicator.build(widgetContext, handles.continuePanel.content(), continueDesc);

        gts::ui::UiStackDesc choiceStackDesc;
        UiLayoutSpec         choiceLayout;
        choiceLayout.constraints.preferredWidth      = layout.choiceStack.width;
        choiceLayout.constraints.preferredHeight     = {UiLayoutUnit::Content, 0.0f};
        choiceLayout.constraints.horizontalAlignment = layout.choiceStack.horizontalAlignment;
        choiceLayout.constraints.verticalAlignment   = layout.choiceStack.verticalAlignment;
        choiceLayout.margin                          = layout.choiceStack.margin;
        choiceStackDesc.layout                       = choiceLayout;
        choiceStackDesc.axis                         = UiLayoutAxis::Vertical;
        choiceStackDesc.crossAxisAlignment           = UiLayoutAlignment::Stretch;
        choiceStackDesc.gapMetric                    = VNThemeMetric::ChoiceGap;
        choiceStackDesc.visible                      = false;
        handles.choiceLayer.build(widgetContext, handles.root, choiceStackDesc);

        handles.choiceButtons.resize(layout.choiceStack.maxChoices);
        const float choiceHeight =
            theme == nullptr ? 0.044f : theme->metricOr(VNThemeMetric::ChoiceButtonHeight, 0.044f);
        const float choiceInset = theme == nullptr ? 0.045f : theme->metricOr(VNThemeMetric::ChoiceLabelInset, 0.045f);
        for (std::size_t i = 0; i < handles.choiceButtons.size(); ++i)
        {
            gts::ui::UiButtonDesc choiceDesc;
            choiceDesc.layout.constraints.preferredHeight = {UiLayoutUnit::Normalized, choiceHeight};
            choiceDesc.labelLayout       = anchored(choiceInset, 0.0f, std::max(0.0f, 1.0f - choiceInset * 2.0f), 1.0f);
            choiceDesc.font              = config.font;
            choiceDesc.styleClass        = VNThemeClass::ChoiceButton;
            choiceDesc.labelStyleClass   = VNThemeClass::ChoiceLabel;
            choiceDesc.horizontalAlign   = UiHorizontalAlign::Left;
            choiceDesc.verticalAlign     = UiVerticalAlign::Middle;
            choiceDesc.wrapMode          = UiTextWrapMode::Word;
            choiceDesc.maxLines          = 2;
            choiceDesc.visible           = false;
            choiceDesc.navigationGroup   = "vn.choices";
            choiceDesc.tabIndex          = static_cast<int>(i);
            choiceDesc.wrapNavigation    = true;
            choiceDesc.accessibilityHint = "Select dialogue choice";
            handles.choiceButtons[i].build(widgetContext, handles.choiceLayer.root(), choiceDesc);
        }
        dimmingDesc.styleClass.clear();
        handles.fade.build(widgetContext, handles.root, dimmingDesc);
    }

    void VNDialogueUi::update(UiCompositionContext& context)
    {
        if (handles.root == UI_INVALID_HANDLE)
            return;

        gts::ui::UiWidgetContext widgetContext(context);

        const bool active = presentation.active;
        setState(widgetContext, handles.root, active, false);
        if (!active)
            return;

        handles.fade.setVisible(widgetContext, presentation.fade > 0);
        context.ui.setPayload(context.surface, handles.fade.root(), UiRectData{UiColor{0, 0, 0, presentation.fade}});
        handles.bubble.setVisible(widgetContext, presentation.ambient);
        setState(widgetContext, handles.stageLayer, !presentation.ambient, false);
        if (presentation.ambient)
        {
            setState(widgetContext, handles.dialogueLayer, false, false);
            setState(widgetContext, handles.choiceLayer.root(), false, false);
            const auto& line = presentation.dialogue;
            handles.speech.setText(widgetContext,
                                   line.speaker.empty() ? line.visibleText : line.speaker + "\n" + line.visibleText);
            return;
        }

        const VNBackground& background = presentation.background;
        const bool showImage = background.mode == VNBackgroundMode::FullscreenImage && !background.imageAsset.empty();
        const bool showColor =
            background.mode == VNBackgroundMode::SolidColor || background.mode == VNBackgroundMode::None;

        setState(widgetContext, handles.backgroundImage.root(), showImage, false);
        setState(widgetContext, handles.backgroundColor.root(), showColor, false);

        if (showImage)
        {
            UiImageData image;
            image.imageAsset = background.imageAsset;
            image.tint       = {1.0f, 1.0f, 1.0f, 1.0f};
            widgetContext.ui.setPayload(widgetContext.surface, handles.backgroundImage.root(), image);
        }

        if (showColor)
        {
            const UiColor color =
                background.mode == VNBackgroundMode::None
                    ? UiColor{0.0f, 0.0f, 0.0f, 0.0f}
                    : UiColor{background.color.r, background.color.g, background.color.b, background.color.a};
            widgetContext.ui.setPayload(widgetContext.surface, handles.backgroundColor.root(), UiRectData{color});
        }
        const float dimming = presentation.dimming;
        const float alpha   = std::clamp(dimming, 0.0f, 1.0f);
        setState(widgetContext, handles.dimming.root(), alpha > 0.0f, false);
        widgetContext.ui.setPayload(
            widgetContext.surface,
            handles.dimming.root(),
            UiRectData{UiColor{config.dimColor.r, config.dimColor.g, config.dimColor.b, config.dimColor.a * alpha}});
        const std::vector<VNSpriteView>& sprites = presentation.sprites;
        for (std::size_t i = 0; i < handles.spriteImages.size(); ++i)
        {
            const UiHandle spriteHandle = handles.spriteImages[i].root();
            if (i >= sprites.size())
            {
                setState(widgetContext, spriteHandle, false, false);
                continue;
            }

            const VNSprite& sprite = sprites[i].sprite;
            const float     width  = std::max(0.0f, sprite.size.x * sprite.scale.x);
            const float     height = std::max(0.0f, sprite.size.y * sprite.scale.y);
            const float     x      = sprite.position.x - width * 0.5f;
            const float     y      = sprite.position.y - height * 0.5f;

            widgetContext.ui.setLayout(widgetContext.surface, spriteHandle, absolute(x, y, width, height));
            setState(widgetContext, spriteHandle, true, false);

            UiImageData image;
            image.imageAsset = sprite.imageAsset;
            image.tint       = {1.0f, 1.0f, 1.0f, std::clamp(sprite.alpha, 0.0f, 1.0f)};
            image.rotation   = sprite.rotation;
            widgetContext.ui.setPayload(widgetContext.surface, spriteHandle, image);
        }
        const VNDialogueState&       dialogue       = presentation.dialogue;
        const VNContinuePromptState& continuePrompt = presentation.continuePrompt;
        const bool                   showDialogue   = dialogue.visible || !dialogue.choices.empty();
        const bool                   showChoices    = !dialogue.choices.empty();
        setState(widgetContext, handles.dialogueLayer, showDialogue, false);
        setState(widgetContext, handles.choiceLayer.root(), showChoices, false);
        handles.panelShadow.setVisible(widgetContext, showDialogue);
        handles.panel.setVisible(widgetContext, showDialogue);
        handles.nameplate.setVisible(widgetContext, showDialogue && !dialogue.speaker.empty());

        if (!showDialogue)
            return;

        handles.speakerText.setVisible(widgetContext, !dialogue.speaker.empty());
        handles.speakerText.setText(widgetContext, dialogue.speaker);

        handles.bodyText.setVisible(widgetContext, dialogue.visible);
        handles.bodyText.setText(widgetContext, dialogue.visibleText);

        const bool showContinue =
            config.showContinuePrompt && continuePrompt.available && dialogue.continueIndicatorVisible && !showChoices;
        handles.continuePanel.setVisible(widgetContext, showContinue);
        handles.continueIndicator.setVisible(widgetContext, showContinue);
        if (showContinue)
        {
            std::string promptText =
                continuePrompt.bindingLabel.empty() ? config.unboundCaption : continuePrompt.bindingLabel;
            if (!config.continueCaption.empty())
            {
                if (!promptText.empty())
                    promptText += "  ";
                promptText += config.continueCaption;
            }
            handles.continueIndicator.setText(widgetContext, promptText);
        }

        for (std::size_t i = 0; i < handles.choiceButtons.size(); ++i)
        {
            const bool visible = i < dialogue.choices.size();
            handles.choiceButtons[i].setVisible(widgetContext, visible);

            if (!visible)
                continue;

            handles.choiceButtons[i].setText(widgetContext, dialogue.choices[i].label);
        }
    }

    void VNDialogueUi::onEvent(UiCompositionContext& context, UiEvent& event)
    {
        if (presentation.fade > 0 || event.phase != UiEventPhase::Target)
            return;
        gts::ui::UiWidgetContext widgetContext(context);
        if (event.type != UiEventType::PointerClick && event.type != UiEventType::NavigationSubmit)
            return;

        for (std::size_t i = 0; i < handles.choiceButtons.size(); ++i)
        {
            handles.choiceButtons[i].onEvent(widgetContext, event);
            if (handles.choiceButtons[i].consumePressed())
            {
                clickedChoiceIndex = static_cast<int>(i);
                event.consume();
                event.preventDefault();
                return;
            }
        }
    }

    void VNDialogueUi::destroy(UiCompositionContext& context)
    {
        if (handles.root != UI_INVALID_HANDLE)
            context.ui.removeNode(context.surface, handles.root);
        handles = VNDialogueUiHandles{};
    }

    int VNDialogueUi::consumeClickedChoiceIndex()
    {
        return std::exchange(clickedChoiceIndex, -1);
    }

    UiLayoutSpec VNDialogueUi::overlaySlotLayout(const VNOverlaySlotLayout& slot)
    {
        UiLayoutSpec layout;
        layout.constraints.preferredWidth      = slot.width;
        layout.constraints.preferredHeight     = slot.height;
        layout.constraints.horizontalAlignment = slot.horizontalAlignment;
        layout.constraints.verticalAlignment   = slot.verticalAlignment;
        layout.margin                          = slot.margin;
        return layout;
    }

    UiLayoutSpec VNDialogueUi::contentSlotLayout(const VNContentSlotLayout& slot)
    {
        return anchored(slot.inset.left,
                        slot.inset.top,
                        std::max(0.0f, 1.0f - slot.inset.left - slot.inset.right),
                        std::max(0.0f, 1.0f - slot.inset.top - slot.inset.bottom));
    }

    UiLayoutSpec VNDialogueUi::anchored(float x, float y, float width, float height)
    {
        UiLayoutSpec layout;
        layout.positionMode = UiPositionMode::Anchored;
        layout.widthMode    = UiSizeMode::FromAnchors;
        layout.heightMode   = UiSizeMode::FromAnchors;
        layout.anchorMin    = {x, y};
        layout.anchorMax    = {x + width, y + height};
        return layout;
    }

    UiLayoutSpec VNDialogueUi::absolute(float x, float y, float width, float height)
    {
        UiLayoutSpec layout;
        layout.positionMode = UiPositionMode::Absolute;
        layout.widthMode    = UiSizeMode::Fixed;
        layout.heightMode   = UiSizeMode::Fixed;
        layout.offsetMin    = {x, y};
        layout.fixedWidth   = width;
        layout.fixedHeight  = height;
        return layout;
    }

    void VNDialogueUi::setState(gts::ui::UiWidgetContext& context, UiHandle handle, bool visible, bool interactable)
    {
        if (handle == UI_INVALID_HANDLE)
            return;

        UiStateFlags state;
        if (const UiNode* node = context.ui.findNode(context.surface, handle))
            state = node->state;

        state.visible      = visible;
        state.enabled      = visible;
        state.interactable = visible && interactable;
        if (!visible)
        {
            state.hovered = false;
            state.focused = false;
            state.pressed = false;
        }
        context.ui.setState(context.surface, handle, state);
    }

} // namespace gts::vn
