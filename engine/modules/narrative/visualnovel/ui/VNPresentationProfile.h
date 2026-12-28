#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "UiLayout.h"
#include "UiPanelSkin.h"
#include "UiTheme.h"
#include "UiTypes.h"
#include "VNTypes.h"

namespace gts::vn
{
    namespace VNThemeClass
    {
        inline constexpr const char* StageBackground         = "VN.Stage.Background";
        inline constexpr const char* StageDimming            = "VN.Stage.Dimming";
        inline constexpr const char* InteractionSlot         = "Interaction.Slot";
        inline constexpr const char* DialoguePanelShadow     = "VN.Dialogue.PanelShadow";
        inline constexpr const char* DialoguePanel           = "VN.Dialogue.Panel";
        inline constexpr const char* DialogueNameplate       = "VN.Dialogue.Nameplate";
        inline constexpr const char* SpeakerText             = "VN.Text.Speaker";
        inline constexpr const char* BodyText                = "VN.Text.Body";
        inline constexpr const char* ContinueText            = "VN.Text.Continue";
        inline constexpr const char* ContinuePanel           = "VN.Continue.Panel";
        inline constexpr const char* ChoiceButton            = "VN.Choice.Button";
        inline constexpr const char* ChoiceLabel             = "VN.Choice.Label";
        inline constexpr const char* MerchantWindow          = "Merchant.Window";
        inline constexpr const char* MerchantHeader          = "Merchant.Header";
        inline constexpr const char* MerchantItemRow         = "Merchant.ItemRow";
        inline constexpr const char* MerchantPrice           = "Merchant.Price";
        inline constexpr const char* MerchantPlayerInventory = "Merchant.PlayerInventory";
        inline constexpr const char* MerchantVendorInventory = "Merchant.VendorInventory";
        inline constexpr const char* MerchantActionButton    = "Merchant.ActionButton";
        inline constexpr const char* MerchantDisabledItem    = "Merchant.DisabledItem";
        inline constexpr const char* MerchantHighlightedItem = "Merchant.HighlightedItem";
    } // namespace VNThemeClass

    namespace VNThemeMetric
    {
        inline constexpr const char* InteractionGap     = "Interaction.Gap";
        inline constexpr const char* InteractionPadding = "Interaction.Padding";
        inline constexpr const char* ChoiceGap          = "VN.Choice.Gap";
        inline constexpr const char* ChoiceButtonHeight = "VN.Choice.ButtonHeight";
        inline constexpr const char* ChoiceLabelInset   = "VN.Choice.LabelInset";
        inline constexpr const char* PanelShadowOffsetX = "VN.Dialogue.ShadowOffsetX";
        inline constexpr const char* PanelShadowOffsetY = "VN.Dialogue.ShadowOffsetY";
    } // namespace VNThemeMetric

    struct VNDialogueBoxSkin
    {
        UiPanelSkin      panelShadow;
        UiPanelSkin      panel;
        UiPanelSkin      nameplate;
        UiPanelSkin      continuePrompt;
        UiPanelStateSkin choice;
        UiColor          speakerText       = {1.0f, 0.90f, 0.58f, 1.0f};
        UiColor          bodyText          = {0.94f, 0.96f, 0.92f, 1.0f};
        UiColor          choiceText        = {0.94f, 0.96f, 0.92f, 1.0f};
        UiColor          continueIndicator = {1.0f, 0.90f, 0.58f, 1.0f};
        UiThickness      textPadding;
        float            speakerTextScale  = 0.022f;
        float            bodyTextScale     = 0.023f;
        float            choiceTextScale   = 0.020f;
        float            continueTextScale = 0.018f;
    };

    struct VNOverlaySlotLayout
    {
        UiLayoutLength    width               = {UiLayoutUnit::Percent, 1.0f};
        UiLayoutLength    height              = {UiLayoutUnit::Percent, 1.0f};
        UiLayoutAlignment horizontalAlignment = UiLayoutAlignment::Stretch;
        UiLayoutAlignment verticalAlignment   = UiLayoutAlignment::Stretch;
        UiThickness       margin;
    };

    struct VNContentSlotLayout
    {
        UiThickness inset;
    };

    struct VNChoiceStackLayout
    {
        UiLayoutLength    width               = {UiLayoutUnit::Percent, 1.0f};
        UiLayoutLength    heightBudget        = {UiLayoutUnit::Normalized, 0.0f};
        UiLayoutAlignment horizontalAlignment = UiLayoutAlignment::End;
        UiLayoutAlignment verticalAlignment   = UiLayoutAlignment::Center;
        UiThickness       margin;
        float             gap        = 0.0f;
        std::size_t       maxChoices = 6;
    };

    struct VNInteractionLayout
    {
        // Compatibility layout seeds for existing VN content. New authoring
        // should set VNPresentationProfile::layoutAuthoring to Semantic and
        // fill interactionLayout instead of adding more raw rectangles here.
        // Semantic slots now define the defaults directly and are the only layout.
        VNOverlaySlotLayout dialoguePanel{{UiLayoutUnit::Normalized, 0.88f},
                                          {UiLayoutUnit::Normalized, 0.22f},
                                          UiLayoutAlignment::Center,
                                          UiLayoutAlignment::End,
                                          {.bottom = 0.06f}};
        VNOverlaySlotLayout nameplateSlot{{UiLayoutUnit::Percent, 0.32f},
                                          {UiLayoutUnit::Percent, 0.18f},
                                          UiLayoutAlignment::Start,
                                          UiLayoutAlignment::Start,
                                          {.left = 0.04f, .top = -0.09f}};
        VNContentSlotLayout speakerTextSlot{{0.06f, 0.0f, 0.06f, 0.0f}};
        VNContentSlotLayout bodyTextSlot{{0.045f, 0.26f, 0.075f, 0.18f}};
        VNOverlaySlotLayout continuePromptSlot{{UiLayoutUnit::Percent, 0.31f},
                                               {UiLayoutUnit::Percent, 0.15f},
                                               UiLayoutAlignment::End,
                                               UiLayoutAlignment::End,
                                               {.bottom = -0.04f}};
        VNChoiceStackLayout choiceStack{{UiLayoutUnit::Normalized, 0.38f},
                                        {UiLayoutUnit::Normalized, 0.30f},
                                        UiLayoutAlignment::End,
                                        UiLayoutAlignment::Center,
                                        {.right = 0.06f},
                                        0.0042f,
                                        6};
        VNOverlaySlotLayout interactionSlot{{UiLayoutUnit::Percent, 0.88f},
                                            {UiLayoutUnit::Percent, 0.56f},
                                            UiLayoutAlignment::End,
                                            UiLayoutAlignment::Start,
                                            {.top = 0.11f, .right = 0.06f}};
        std::size_t         maxSprites = 8;
    };

    struct VNPresentationProfile
    {
        VNDialogueBoxSkin     dialogueSkin;
        VNInteractionLayout   interactionLayout;
        VNSpriteMotionProfile motionProfile;
    };

    UiLayoutLength vnPercent(float value);

    UiLayoutLength vnNormalized(float value);

    VNOverlaySlotLayout vnOverlaySlot(UiLayoutLength    width,
                                      UiLayoutLength    height,
                                      UiLayoutAlignment horizontalAlignment,
                                      UiLayoutAlignment verticalAlignment,
                                      UiThickness       margin = {});

    VNContentSlotLayout vnContentSlot(UiThickness inset);

    UiPanelSkin solidPanelSkin(UiColor color, UiThickness padding = {});

    UiPanelSkin
    imagePanelSkin(const std::string& imageAsset, UiColor tint = {1.0f, 1.0f, 1.0f, 1.0f}, UiThickness padding = {});

    UiPanelSkin nineSlicePanelSkin(const std::string& imageAsset,
                                   UiThickness        slice,
                                   UiColor            tint    = {1.0f, 1.0f, 1.0f, 1.0f},
                                   UiThickness        padding = {});

    VNPresentationProfile defaultVNPresentationProfile();

    UiTheme vnThemeFromPresentationProfile(const VNPresentationProfile& profile, const UiTheme* parentTheme = nullptr);
} // namespace gts::vn
