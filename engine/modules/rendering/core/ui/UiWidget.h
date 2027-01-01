#pragma once

#include <functional>
#include <optional>
#include <string>

#include "BitmapFont.h"
#include "UiComposition.h"
#include "UiPanelSkin.h"
#include "UiAccessibilityTypes.h"
#include "UiAnimationTypes.h"
#include "UiBindingTypes.h"
#include "UiDragTypes.h"
#include "UiNavigationTypes.h"

class UiSystem;

namespace gts::ui
{
    struct UiWidgetContext
    {
        explicit UiWidgetContext(UiSystem& inUi);

        explicit UiWidgetContext(UiCompositionContext& context);

        UiSystem&   ui;
        UiDocument& document;
        // Optional borrow for the current widget/composition call.
        IUiResourceProvider* resources       = nullptr;
        UiSurfaceId          surface         = UI_DEFAULT_SURFACE;
        UiMountId            mount           = UI_INVALID_MOUNT;
        UiHandle             compositionRoot = UI_INVALID_HANDLE;
    };

    UiLayoutSpec fillLayout();

    bool eventTargetsHandle(const UiEvent& event, UiHandle handle);

    void setWidgetState(UiWidgetContext& context, UiHandle handle, bool visible, bool enabled, bool interactable);

    class UiWidget
    {
        public:
        virtual ~UiWidget();

        UiHandle root() const;
        bool     valid() const;

        virtual void destroy(UiWidgetContext& context);

        virtual void onEvent(UiWidgetContext& /*context*/, UiEvent& /*event*/);

        bool contains(const UiEvent& event) const;

        protected:
        UiHandle rootHandle = UI_INVALID_HANDLE;
    };

    struct UiLabelDesc
    {
        UiLayoutSpec              layout;
        std::string               text;
        BitmapFont*               font         = nullptr;
        std::string               styleClass   = "Text.Body";
        UiSemanticRole            semanticRole = UiSemanticRole::Label;
        std::string               accessibilityName;
        std::string               accessibilityDescription;
        std::string               accessibilityHint;
        UiAccessibilityLiveRegion liveRegion          = UiAccessibilityLiveRegion::Off;
        bool                      accessibilityHidden = false;
        std::optional<UiColor>    color;
        std::optional<float>      scale;
        std::optional<float>      lineHeight;
        std::optional<float>      letterSpacing;
        UiTextWrapMode            wrapMode        = UiTextWrapMode::None;
        UiHorizontalAlign         horizontalAlign = UiHorizontalAlign::Left;
        UiVerticalAlign           verticalAlign   = UiVerticalAlign::Top;
        int                       maxLines        = 0;
        bool                      visible         = true;
        float                     fontSizePixels  = 0.0f;
    };

    class UiLabelWidget : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiLabelDesc& desc);

        void setText(UiWidgetContext& context, const std::string& text);

        UiBindingId bindText(UiWidgetContext& context, UiBindingSource source, UiBindingFormatter formatter = {});

        UiBindingId bindVisible(UiWidgetContext& context, UiBindingSource source);

        void setVisible(UiWidgetContext& context, bool visible);
    };

    struct UiPanelDesc
    {
        UiLayoutSpec                    layout;
        std::string                     styleClass = "Panel";
        UiThickness                     padding;
        std::string                     uniformPaddingMetric;
        bool                            visible         = true;
        bool                            enabled         = true;
        bool                            interactable    = false;
        bool                            exposeSemantics = false;
        UiSemanticRole                  semanticRole    = UiSemanticRole::Panel;
        std::string                     accessibilityName;
        std::string                     accessibilityDescription;
        std::string                     accessibilityHint;
        UiAccessibilityLiveRegion       liveRegion = UiAccessibilityLiveRegion::Off;
        std::optional<UiDragSourceDesc> dragSource;
        std::optional<UiDropTargetDesc> dropTarget;
    };

    class UiPanelWidget : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiPanelDesc& desc);

        UiHandle content() const;

        void setVisible(UiWidgetContext& context, bool visible);

        UiBindingId bindVisible(UiWidgetContext& context, UiBindingSource source);

        void destroy(UiWidgetContext& context) override;

        private:
        UiHandle contentHandle = UI_INVALID_HANDLE;
        bool     enabled       = true;
        bool     interactable  = false;
    };

    struct UiButtonDesc
    {
        UiLayoutSpec                         layout;
        UiLayoutSpec                         labelLayout = fillLayout();
        std::string                          text;
        BitmapFont*                          font            = nullptr;
        std::string                          styleClass      = "Button";
        std::string                          labelStyleClass = "Text.Body";
        std::optional<UiPanelStateSkin>      panelStateSkin;
        std::optional<UiColor>               textColor;
        std::optional<float>                 textScale;
        std::optional<float>                 lineHeight;
        std::optional<float>                 letterSpacing;
        UiHorizontalAlign                    horizontalAlign = UiHorizontalAlign::Center;
        UiVerticalAlign                      verticalAlign   = UiVerticalAlign::Middle;
        UiTextWrapMode                       wrapMode        = UiTextWrapMode::None;
        int                                  maxLines        = 0;
        bool                                 visible         = true;
        bool                                 enabled         = true;
        bool                                 consumeClick    = true;
        bool                                 preventDefault  = true;
        bool                                 focusable       = true;
        UiNavigationRole                     navigationRole  = UiNavigationRole::Button;
        UiSemanticRole                       semanticRole    = UiSemanticRole::Button;
        std::string                          accessibilityName;
        std::string                          accessibilityDescription;
        std::string                          accessibilityHint;
        UiAccessibilityLiveRegion            liveRegion = UiAccessibilityLiveRegion::Off;
        std::string                          navigationGroup;
        int                                  tabIndex       = UI_NAVIGATION_AUTO_TAB_INDEX;
        bool                                 wrapNavigation = false;
        std::optional<UiDragSourceDesc>      dragSource;
        std::optional<UiDropTargetDesc>      dropTarget;
        std::optional<UiStyleTransitionDesc> stateAnimation;
        std::function<void()>                onPressed;
        UiHandle                             tooltip        = UI_INVALID_HANDLE;
        float                                fontSizePixels = 0.0f;
        bool                                 circular       = false;
    };

    struct UiButtonColors
    {
        UiColor fill;
        UiColor text;
        UiColor border;
    };

    struct UiButtonStyle
    {
        UiButtonColors normal;
        UiButtonColors active;
        UiColor        hoverFill;
        UiColor        pressedFill;
        UiColor        disabledFill;
        UiColor        disabledText;
        UiColor        highlightText;
        UiColor        focusBorder;
        UiColor        focusBackdrop;
        float          borderWidth  = 0.0f;
        float          focusWidth   = 0.0f;
        float          cornerRadius = 0.0f;
    };

    struct UiButtonState
    {
        bool visible = true;
        bool enabled = true;
        bool active  = false;
    };

    class UiButtonWidget : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiButtonDesc& desc);

        void sync(UiWidgetContext& context, const std::string& text, UiButtonState state, const UiButtonStyle& style);
        void setSelected(UiWidgetContext& context, bool selected);

        UiHandle label() const;

        void setText(UiWidgetContext& context, const std::string& text);

        UiBindingId bindText(UiWidgetContext& context, UiBindingSource source, UiBindingFormatter formatter = {});

        void setEnabled(UiWidgetContext& context, bool enabled);

        UiBindingId bindEnabled(UiWidgetContext& context, UiBindingSource source);

        void setVisible(UiWidgetContext& context, bool visible);

        UiBindingId bindVisible(UiWidgetContext& context, UiBindingSource source);

        bool consumePressed();

        void onEvent(UiWidgetContext& context, UiEvent& event) override;

        void destroy(UiWidgetContext& context) override;

        private:
        void applyText(UiWidgetContext& context);

        void applyButtonState(UiWidgetContext& context);

        void applyPanelStateSkin(UiWidgetContext& context);

        void applyStateAnimation(UiWidgetContext& context);

        UiButtonDesc buttonDesc;
        UiHandle     labelHandle    = UI_INVALID_HANDLE;
        bool         pressed        = false;
        UiStyleState lastStyleState = UiStyleState::Normal;
    };

    struct UiImageDesc
    {
        UiLayoutSpec    layout;
        std::string     imageAsset;
        texture_id_type textureID   = 0;
        UiColor         tint        = {1.0f, 1.0f, 1.0f, 1.0f};
        float           imageAspect = 1.0f;
        float           rotation    = 0.0f;
        bool            fitInside   = false;
        bool            visible     = true;
        bool            decorative  = true;
        std::string     accessibilityName;
        std::string     accessibilityDescription;
    };

    class UiImageWidget : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiImageDesc& desc);

        UiBindingId bindImageAsset(UiWidgetContext& context, UiBindingSource source);

        void setVisible(UiWidgetContext& context, bool visible);

        UiBindingId
        bindTint(UiWidgetContext& context, UiBindingSource source, std::optional<UiAnimationTiming> animation = {});
    };

    struct UiStackDesc
    {
        UiLayoutSpec      layout;
        UiLayoutAxis      axis               = UiLayoutAxis::Vertical;
        UiLayoutAlignment mainAxisAlignment  = UiLayoutAlignment::Start;
        UiLayoutAlignment crossAxisAlignment = UiLayoutAlignment::Stretch;
        float             gap                = 0.0f;
        std::string       gapMetric;
        bool              visible = true;
    };

    class UiStackWidget : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiStackDesc& desc);

        void setVisible(UiWidgetContext& context, bool visible);
    };

    struct UiSpacerDesc
    {
        UiLayoutSpec layout;
        bool         visible = true;
    };

    class UiSpacerWidget : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiSpacerDesc& desc);

        void setVisible(UiWidgetContext& context, bool visible);
    };

    struct UiSeparatorDesc
    {
        UiLayoutSpec layout;
        std::string  styleClass = "Separator";
        bool         visible    = true;
    };

    class UiSeparatorWidget : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiSeparatorDesc& desc);

        void setVisible(UiWidgetContext& context, bool visible);
    };

    struct UiScrollViewDesc
    {
        UiLayoutSpec layout;
        UiVec2       contentOffset;
        bool         visible = true;
        float        wheelStepPixels = 0.0f;
        UiColor      indicatorColor  = {0, 0, 0, 0};
    };

    class UiScrollViewWidget : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiScrollViewDesc& desc);

        void setVisible(UiWidgetContext& context, bool visible);

        void setContentOffset(UiWidgetContext& context, UiVec2 offset);

        void reveal(UiWidgetContext& context, UiHandle descendant);
        void onEvent(UiWidgetContext& context, UiEvent& event) override;

        private:
        float wheelStepPixels = 0.0f;
    };

    struct UiRadialProgressDesc
    {
        UiLayoutSpec layout;
        UiColor      trackColor{0, 0, 0, 0.4f};
        UiColor      fillColor;
        float        widthPixels = 3;
        float        value       = 0;
        bool         clockwise   = true;
        bool         visible     = true;
        std::string  accessibilityName;
    };

    class UiRadialProgressWidget : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiRadialProgressDesc& desc);
        void setVisible(UiWidgetContext& context, bool visible);
        void setValue(UiWidgetContext& context, float value);
    };

    struct UiProgressBarDesc
    {
        UiLayoutSpec              layout;
        std::string               trackStyleClass = "ProgressBar.Track";
        std::string               fillStyleClass  = "ProgressBar.Fill";
        float                     value           = 0.0f;
        bool                      visible         = true;
        std::string               accessibilityName;
        std::string               accessibilityDescription;
        std::string               accessibilityHint;
        UiAccessibilityLiveRegion liveRegion = UiAccessibilityLiveRegion::Off;
    };

    class UiProgressBarWidget : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiProgressBarDesc& desc);

        UiHandle fill() const;

        void setVisible(UiWidgetContext& context, bool visible);

        void setValue(UiWidgetContext& context, float value);

        UiBindingId
        bindValue(UiWidgetContext& context, UiBindingSource source, std::optional<UiAnimationTiming> animation = {});

        void destroy(UiWidgetContext& context) override;

        private:
        void applySemantics(UiWidgetContext& context);

        UiProgressBarDesc progressDesc;
        UiHandle          fillHandle = UI_INVALID_HANDLE;
    };
} // namespace gts::ui
