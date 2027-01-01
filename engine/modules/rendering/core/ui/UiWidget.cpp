#include "UiWidget.h"

#include <algorithm>
#include <utility>
#include <variant>

#include "UiAccessibilityManager.h"
#include "UiFocusManager.h"
#include "UiNode.h"
#include "UiSurface.h"
#include "UiSystem.h"
#include "UiTheme.h"

namespace gts::ui
{
    UiLayoutSpec fillLayout()
    {
        UiLayoutSpec layout;
        layout.positionMode = UiPositionMode::Anchored;
        layout.widthMode    = UiSizeMode::FromAnchors;
        layout.heightMode   = UiSizeMode::FromAnchors;
        layout.anchorMin    = {0.0f, 0.0f};
        layout.anchorMax    = {1.0f, 1.0f};
        return layout;
    }

    bool eventTargetsHandle(const UiEvent& event, UiHandle handle)
    {
        if (handle == UI_INVALID_HANDLE)
            return false;
        if (event.target == handle)
            return true;

        return std::find(event.targetPath.begin(), event.targetPath.end(), handle) != event.targetPath.end();
    }

    void setWidgetState(UiWidgetContext& context, UiHandle handle, bool visible, bool enabled, bool interactable)
    {
        UiStateFlags state;
        if (const UiNode* node = context.ui.findNode(context.surface, handle))
            state = node->state;

        state.visible      = visible;
        state.enabled      = enabled;
        state.interactable = interactable;
        if (!visible || !enabled)
        {
            state.hovered = false;
            state.focused = false;
            state.pressed = false;
        }

        context.ui.setState(context.surface, handle, state);
    }

    UiWidgetContext::UiWidgetContext(UiSystem& inUi)
        : ui(inUi), document(inUi.getDocument()), surface(inUi.getDefaultSurface()), compositionRoot(inUi.getRoot())
    {
    }

    UiWidgetContext::UiWidgetContext(UiCompositionContext& context)
        : ui(context.ui), document(context.document), resources(context.resources), surface(context.surface),
          mount(context.mount), compositionRoot(context.root)
    {
    }

    void UiLabelWidget::build(UiWidgetContext& context, UiHandle parent, const UiLabelDesc& desc)
    {
        rootHandle = context.ui.createNode(context.surface, UiNodeType::Text, parent);
        context.ui.setLayout(context.surface, rootHandle, desc.layout);
        setWidgetState(context, rootHandle, desc.visible, false, false);
        {
            UiTextData payload;
            payload.text            = desc.text;
            payload.wrapMode        = desc.wrapMode;
            payload.horizontalAlign = desc.horizontalAlign;
            payload.verticalAlign   = desc.verticalAlign;
            payload.maxLines        = desc.maxLines;
            if (desc.color)
                payload.color = *desc.color;
            if (desc.scale)
                payload.scale = *desc.scale;
            payload.fontSizePixels = desc.fontSizePixels;
            if (desc.lineHeight)
                payload.lineHeight = *desc.lineHeight;
            if (desc.letterSpacing)
                payload.letterSpacing = *desc.letterSpacing;
            context.ui.setPayload(context.surface, rootHandle, payload);

            if (!desc.styleClass.empty())
                context.ui.setStyleClass(context.surface, rootHandle, desc.styleClass);
        }
        setText(context, desc.text);
        if (desc.font != nullptr)
            context.ui.setTextFont(context.surface, rootHandle, desc.font);
        {
            if (rootHandle == UI_INVALID_HANDLE || desc.accessibilityHidden)
                return;

            UiSemanticDesc semantic;
            semantic.role        = desc.semanticRole;
            semantic.name        = desc.accessibilityName;
            semantic.description = desc.accessibilityDescription;
            semantic.hint        = desc.accessibilityHint;
            semantic.value       = desc.text;
            semantic.liveRegion  = desc.liveRegion;
            semantic.ownerMount  = context.mount;
            context.ui.setSemantics(context.surface, rootHandle, semantic);
        }
    }

    void UiLabelWidget::setText(UiWidgetContext& context, const std::string& text)
    {
        if (rootHandle == UI_INVALID_HANDLE)
            return;

        UiTextData    payload;
        const UiNode* node = context.ui.findNode(context.surface, rootHandle);
        if (node != nullptr && node->type == UiNodeType::Text)
            payload = std::get<UiTextData>(node->payload);
        payload.text = text;
        context.ui.setPayload(context.surface, rootHandle, payload);
        if (UiAccessibilityManager* accessibility = context.ui.accessibilityManager(context.surface))
        {
            accessibility->applyBindingValue(
                context.document, rootHandle, UiBindableProperty::Text, UiBindingValue{text});
        }
    }

    UiBindingId UiLabelWidget::bindText(UiWidgetContext& context, UiBindingSource source, UiBindingFormatter formatter)
    {
        UiBindingDesc desc;
        desc.target              = rootHandle;
        desc.property            = UiBindableProperty::Text;
        desc.source              = std::move(source);
        desc.formatter           = std::move(formatter);
        desc.ownerMount          = context.mount;
        desc.accessibilityTarget = rootHandle;
        return context.ui.bind(context.surface, desc);
    }

    UiBindingId UiLabelWidget::bindVisible(UiWidgetContext& context, UiBindingSource source)
    {
        UiBindingDesc desc;
        desc.target     = rootHandle;
        desc.property   = UiBindableProperty::Visible;
        desc.source     = std::move(source);
        desc.ownerMount = context.mount;
        return context.ui.bind(context.surface, desc);
    }

    void UiLabelWidget::setVisible(UiWidgetContext& context, bool visible)
    {
        setWidgetState(context, rootHandle, visible, false, false);
    }

    void UiPanelWidget::build(UiWidgetContext& context, UiHandle parent, const UiPanelDesc& desc)
    {
        enabled      = desc.enabled;
        interactable = desc.interactable;
        rootHandle   = context.ui.createNode(context.surface, UiNodeType::Rect, parent);
        context.ui.setLayout(context.surface, rootHandle, desc.layout);
        setWidgetState(context, rootHandle, desc.visible, desc.enabled, desc.interactable);
        if (!desc.styleClass.empty())
            context.ui.setStyleClass(context.surface, rootHandle, desc.styleClass);
        context.ui.setPayload(context.surface, rootHandle, UiRectData{});
        if (desc.exposeSemantics)
        {
            UiSemanticDesc semantic;
            semantic.role        = desc.semanticRole;
            semantic.name        = desc.accessibilityName;
            semantic.description = desc.accessibilityDescription;
            semantic.hint        = desc.accessibilityHint;
            semantic.liveRegion  = desc.liveRegion;
            semantic.ownerMount  = context.mount;
            context.ui.setSemantics(context.surface, rootHandle, semantic);
        }
        if (desc.dragSource)
            context.ui.registerDragSource(context.surface, rootHandle, *desc.dragSource);
        if (desc.dropTarget)
            context.ui.registerDropTarget(context.surface, rootHandle, *desc.dropTarget);

        contentHandle              = context.ui.createNode(context.surface, UiNodeType::Container, rootHandle);
        UiLayoutSpec contentLayout = fillLayout();
        {
            UiThickness    padding = desc.padding;
            const UiTheme* theme   = context.ui.theme(context.surface);

            if (theme != nullptr && !desc.styleClass.empty())
            {
                UiComputedStyle style;
                if (theme->resolveStyle(desc.styleClass, UiStyleState::Normal, style))
                {
                    if (style.hasPadding)
                        padding = style.padding;
                    else if (style.hasSkin)
                        padding = style.skin.contentPadding;
                }
            }

            if (!desc.uniformPaddingMetric.empty())
            {
                const float value = theme == nullptr ? 0.0f : theme->metricOr(desc.uniformPaddingMetric, 0.0f);
                padding           = {value, value, value, value};
            }

            contentLayout.padding = padding;
        }
        context.ui.setLayout(context.surface, contentHandle, contentLayout);
        setWidgetState(context, contentHandle, desc.visible, desc.enabled, false);
    }

    UiHandle UiPanelWidget::content() const
    {
        return contentHandle;
    }

    void UiPanelWidget::setVisible(UiWidgetContext& context, bool visible)
    {
        setWidgetState(context, rootHandle, visible, visible && enabled, interactable && visible && enabled);
        setWidgetState(context, contentHandle, visible, visible && enabled, false);
    }

    UiBindingId UiPanelWidget::bindVisible(UiWidgetContext& context, UiBindingSource source)
    {
        UiBindingDesc desc;
        desc.target     = rootHandle;
        desc.property   = UiBindableProperty::Visible;
        desc.source     = std::move(source);
        desc.ownerMount = context.mount;
        return context.ui.bind(context.surface, desc);
    }

    void UiPanelWidget::destroy(UiWidgetContext& context)
    {
        context.ui.unregisterDragSource(context.surface, rootHandle);
        context.ui.unregisterDropTarget(context.surface, rootHandle);
        UiWidget::destroy(context);
        contentHandle = UI_INVALID_HANDLE;
    }

    void UiButtonWidget::build(UiWidgetContext& context, UiHandle parent, const UiButtonDesc& desc)
    {
        buttonDesc = desc;
        pressed    = false;

        const auto shape = desc.circular ? UiNodeType::Circle : UiNodeType::Rect;
        rootHandle       = context.ui.createNode(context.surface, shape, parent);
        context.ui.setLayout(context.surface, rootHandle, desc.layout);
        if (!desc.styleClass.empty())
            context.ui.setStyleClass(context.surface, rootHandle, desc.styleClass);
        if (desc.circular)
            context.ui.setPayload(context.surface, rootHandle, UiCircleData{.segments = 64, .fitInside = true});
        if (buttonDesc.focusable && rootHandle != UI_INVALID_HANDLE)
        {

            UiNavigationNodeDesc navigation;
            navigation.role             = buttonDesc.navigationRole;
            navigation.group            = buttonDesc.navigationGroup;
            navigation.tabIndex         = buttonDesc.tabIndex;
            navigation.wrapNavigation   = buttonDesc.wrapNavigation;
            navigation.activateOnSubmit = true;
            context.ui.registerNavigationNode(context.surface, rootHandle, navigation);
        }
        if (desc.dragSource)
            context.ui.registerDragSource(context.surface, rootHandle, *desc.dragSource);
        if (desc.dropTarget)
            context.ui.registerDropTarget(context.surface, rootHandle, *desc.dropTarget);

        labelHandle = context.ui.createNode(context.surface, UiNodeType::Text, rootHandle);
        context.ui.setLayout(context.surface, labelHandle, desc.labelLayout);
        if (!desc.labelStyleClass.empty())
            context.ui.setStyleClass(context.surface, labelHandle, desc.labelStyleClass);
        if (desc.font != nullptr)
            context.ui.setTextFont(context.surface, labelHandle, desc.font);

        applyText(context);
        if (rootHandle != UI_INVALID_HANDLE)
        {

            UiSemanticDesc semantic;
            semantic.role        = buttonDesc.semanticRole;
            semantic.relationships.tooltip = buttonDesc.tooltip;
            semantic.name        = buttonDesc.accessibilityName;
            semantic.description = buttonDesc.accessibilityDescription;
            semantic.hint        = buttonDesc.accessibilityHint;
            semantic.value       = buttonDesc.text;
            semantic.liveRegion  = buttonDesc.liveRegion;
            semantic.ownerMount  = context.mount;
            if (labelHandle != UI_INVALID_HANDLE)
                semantic.relationships.labelledBy.push_back(labelHandle);
            context.ui.setSemantics(context.surface, rootHandle, semantic);
        }
        applyButtonState(context);
        if (const auto* node = context.document.findNode(rootHandle))
            lastStyleState = uiStyleStateFromFlags(node->state);
    }

    void UiButtonWidget::sync(UiWidgetContext&     context,
                              const std::string&   text,
                              UiButtonState        state,
                              const UiButtonStyle& style)
    {
        if (buttonDesc.visible != state.visible || buttonDesc.enabled != state.enabled)
        {
            buttonDesc.visible = state.visible;
            buttonDesc.enabled = state.enabled;
            applyButtonState(context);
            applyStateAnimation(context);
        }
        if (!state.visible)
            return;
        if (buttonDesc.semanticRole == UiSemanticRole::ListItem || buttonDesc.semanticRole == UiSemanticRole::Tab ||
            buttonDesc.semanticRole == UiSemanticRole::MenuItem)
            setSelected(context, state.active);

        const auto* node = context.document.findNode(rootHandle);
        if (!node)
            return;

        auto       colors      = state.active ? style.active : style.normal;
        const auto interaction = uiStyleStateFromFlags(node->state);
        if (interaction == UiStyleState::Pressed)
            colors.fill = style.pressedFill;
        else if (!state.active && interaction == UiStyleState::Disabled)
        {
            colors.fill = style.disabledFill;
            colors.text = style.disabledText;
        }
        else if (!state.active && interaction == UiStyleState::Hover)
        {
            colors.fill = style.hoverFill;
            colors.text = style.highlightText;
        }

        // Keyboard focus can coexist with a hover or press on the same control.
        const bool focused =
            node->state.focused &&
            context.ui.findSurface(context.surface)->focusManager().navigationFocusedNode() == rootHandle;
        if (focused)
        {
            colors.border = style.focusBorder;
            colors.text   = style.highlightText;
            if (colors.fill.a == 0.0f)
                colors.fill = style.focusBackdrop;
        }

        const float width = focused ? style.focusWidth : style.borderWidth;
        if (buttonDesc.circular)
        {
            UiCircleData face;
            face.fitInside          = true;
            face.segments           = 64;
            face.color              = colors.fill;
            face.stroke.color       = colors.border;
            face.stroke.widthPixels = width;
            context.ui.setPayload(context.surface, rootHandle, face);
        }
        else
        {
            UiRectData face;
            face.usePixelMetrics = true;
            face.color           = colors.fill;
            face.borderColor     = colors.border;
            face.borderThickness = width;
            face.cornerRadius    = style.cornerRadius;
            context.ui.setPayload(context.surface, rootHandle, face);
        }

        const bool colorChanged = buttonDesc.textColor != colors.text;
        buttonDesc.textColor    = colors.text;
        if (buttonDesc.text != text)
            setText(context, text);
        else if (colorChanged)
            applyText(context);
    }

    void UiButtonWidget::setSelected(UiWidgetContext& context, bool selected)
    {
        auto*       accessibility = context.ui.accessibilityManager(context.surface);
        const auto* semantic      = accessibility->semanticDesc(rootHandle);
        if (!semantic || semantic->selected == selected)
            return;
        auto updated     = *semantic;
        updated.selected = selected;
        accessibility->setSemantic(rootHandle, std::move(updated));
    }

    UiHandle UiButtonWidget::label() const
    {
        return labelHandle;
    }

    void UiButtonWidget::setText(UiWidgetContext& context, const std::string& text)
    {
        buttonDesc.text = text;
        applyText(context);
        if (UiAccessibilityManager* accessibility = context.ui.accessibilityManager(context.surface))
        {
            accessibility->applyBindingValue(
                context.document, rootHandle, UiBindableProperty::Text, UiBindingValue{text});
        }
    }

    UiBindingId UiButtonWidget::bindText(UiWidgetContext& context, UiBindingSource source, UiBindingFormatter formatter)
    {
        UiBindingDesc desc;
        desc.target              = labelHandle;
        desc.property            = UiBindableProperty::Text;
        desc.source              = std::move(source);
        desc.formatter           = std::move(formatter);
        desc.ownerMount          = context.mount;
        desc.accessibilityTarget = rootHandle;
        return context.ui.bind(context.surface, desc);
    }

    void UiButtonWidget::setEnabled(UiWidgetContext& context, bool enabled)
    {
        buttonDesc.enabled = enabled;
        applyButtonState(context);
        applyStateAnimation(context);
    }

    UiBindingId UiButtonWidget::bindEnabled(UiWidgetContext& context, UiBindingSource source)
    {
        UiBindingDesc desc;
        desc.target     = rootHandle;
        desc.property   = UiBindableProperty::Enabled;
        desc.source     = std::move(source);
        desc.ownerMount = context.mount;
        return context.ui.bind(context.surface, desc);
    }

    void UiButtonWidget::setVisible(UiWidgetContext& context, bool visible)
    {
        buttonDesc.visible = visible;
        applyButtonState(context);
        applyStateAnimation(context);
    }

    void UiButtonWidget::applyButtonState(UiWidgetContext& context)
    {
        const bool interactive = buttonDesc.visible && buttonDesc.enabled;
        setWidgetState(context, rootHandle, buttonDesc.visible, interactive, interactive);
        setWidgetState(context, labelHandle, buttonDesc.visible, false, false);
        applyPanelStateSkin(context);
    }

    UiBindingId UiButtonWidget::bindVisible(UiWidgetContext& context, UiBindingSource source)
    {
        UiBindingDesc desc;
        desc.target     = rootHandle;
        desc.property   = UiBindableProperty::Visible;
        desc.source     = std::move(source);
        desc.ownerMount = context.mount;
        return context.ui.bind(context.surface, desc);
    }

    bool UiButtonWidget::consumePressed()
    {
        const bool result = pressed;
        pressed           = false;
        return result;
    }

    void UiButtonWidget::onEvent(UiWidgetContext& context, UiEvent& event)
    {
        if (rootHandle == UI_INVALID_HANDLE || !eventTargetsHandle(event, rootHandle))
            return;

        if (event.type == UiEventType::PointerEnter || event.type == UiEventType::PointerLeave ||
            event.type == UiEventType::PointerDown || event.type == UiEventType::PointerUp ||
            event.type == UiEventType::FocusGained || event.type == UiEventType::FocusLost ||
            event.type == UiEventType::NavigationFocus || event.type == UiEventType::NavigationBlur)
        {
            applyPanelStateSkin(context);
            applyStateAnimation(context);
        }

        if (event.phase != UiEventPhase::Target ||
            (event.type != UiEventType::PointerClick && event.type != UiEventType::NavigationSubmit))
        {
            return;
        }

        const UiNode* node = context.ui.findNode(context.surface, rootHandle);
        if (node == nullptr || !node->state.visible || !node->state.enabled)
            return;

        pressed = true;
        if (buttonDesc.onPressed)
            buttonDesc.onPressed();
        context.ui.announceAccessibility(context.surface,
                                         rootHandle,
                                         UiAccessibilityAnnouncementKind::Action,
                                         buttonDesc.accessibilityName.empty() ? buttonDesc.text
                                                                              : buttonDesc.accessibilityName);
        applyPanelStateSkin(context);
        applyStateAnimation(context);

        if (buttonDesc.preventDefault)
            event.preventDefault();
        if (buttonDesc.consumeClick)
            event.consume();
    }

    void UiButtonWidget::destroy(UiWidgetContext& context)
    {
        context.ui.unregisterNavigationNode(context.surface, rootHandle);
        context.ui.unregisterDragSource(context.surface, rootHandle);
        context.ui.unregisterDropTarget(context.surface, rootHandle);
        UiWidget::destroy(context);
        labelHandle = UI_INVALID_HANDLE;
        pressed     = false;
    }

    void UiButtonWidget::applyText(UiWidgetContext& context)
    {
        if (labelHandle == UI_INVALID_HANDLE)
            return;

        UiTextData label;
        label.text            = buttonDesc.text;
        label.horizontalAlign = buttonDesc.horizontalAlign;
        label.verticalAlign   = buttonDesc.verticalAlign;
        label.wrapMode        = buttonDesc.wrapMode;
        label.maxLines        = buttonDesc.maxLines;
        if (buttonDesc.textColor)
            label.color = *buttonDesc.textColor;
        if (buttonDesc.textScale)
            label.scale = *buttonDesc.textScale;
        label.fontSizePixels = buttonDesc.fontSizePixels;
        if (buttonDesc.lineHeight)
            label.lineHeight = *buttonDesc.lineHeight;
        if (buttonDesc.letterSpacing)
            label.letterSpacing = *buttonDesc.letterSpacing;
        context.ui.setPayload(context.surface, labelHandle, label);
    }

    void UiButtonWidget::applyPanelStateSkin(UiWidgetContext& context)
    {
        if (!buttonDesc.panelStateSkin || rootHandle == UI_INVALID_HANDLE)
            return;

        const UiNode* node = context.ui.findNode(context.surface, rootHandle);
        if (node == nullptr)
            return;

        const UiPanelSkin& skin = resolvePanelSkin(*buttonDesc.panelStateSkin, node->state);
        if (skin.type != UiPanelSkinType::SolidColor)
            return;
        if (buttonDesc.circular)
        {
            auto face = std::get<UiCircleData>(node->payload);
            face.color = skin.color;
            context.ui.setPayload(context.surface, rootHandle, face);
        }
        else
            context.ui.setPayload(context.surface, rootHandle, UiRectData{skin.color});
    }

    void UiButtonWidget::applyStateAnimation(UiWidgetContext& context)
    {
        if (!buttonDesc.stateAnimation || rootHandle == UI_INVALID_HANDLE)
            return;

        const UiNode* node = context.ui.findNode(context.surface, rootHandle);
        if (node == nullptr)
            return;

        UiStyleTransitionDesc transitionDesc = *buttonDesc.stateAnimation;
        transitionDesc.fromState             = lastStyleState;
        const UiStyleState targetState       = uiStyleStateFromFlags(node->state);
        context.ui.transitionStyleState(context.surface, rootHandle, targetState, transitionDesc);
        lastStyleState = targetState;
    }

    void UiImageWidget::build(UiWidgetContext& context, UiHandle parent, const UiImageDesc& desc)
    {
        rootHandle = context.ui.createNode(context.surface, UiNodeType::Image, parent);
        context.ui.setLayout(context.surface, rootHandle, desc.layout);
        setWidgetState(context, rootHandle, desc.visible, false, false);

        UiImageData image;
        image.imageAsset  = desc.imageAsset;
        image.textureID   = desc.textureID;
        image.tint        = desc.tint;
        image.imageAspect = desc.imageAspect;
        image.rotation    = desc.rotation;
        image.fitInside   = desc.fitInside;
        context.ui.setPayload(context.surface, rootHandle, image);
        if (!desc.decorative || !desc.accessibilityName.empty())
        {
            UiSemanticDesc semantic;
            semantic.role        = UiSemanticRole::Image;
            semantic.name        = desc.accessibilityName;
            semantic.description = desc.accessibilityDescription;
            semantic.value       = desc.imageAsset;
            semantic.decorative  = desc.decorative && desc.accessibilityName.empty();
            semantic.ownerMount  = context.mount;
            context.ui.setSemantics(context.surface, rootHandle, semantic);
        }
    }

    UiBindingId UiImageWidget::bindImageAsset(UiWidgetContext& context, UiBindingSource source)
    {
        UiBindingDesc desc;
        desc.target     = rootHandle;
        desc.property   = UiBindableProperty::ImageAsset;
        desc.source     = std::move(source);
        desc.ownerMount = context.mount;
        return context.ui.bind(context.surface, desc);
    }

    void UiImageWidget::setVisible(UiWidgetContext& context, bool visible)
    {
        setWidgetState(context, rootHandle, visible, false, false);
    }

    UiBindingId UiImageWidget::bindTint(UiWidgetContext&                 context,
                                        UiBindingSource                  source,
                                        std::optional<UiAnimationTiming> animation)
    {
        UiBindingDesc desc;
        desc.target     = rootHandle;
        desc.property   = UiBindableProperty::ImageTint;
        desc.source     = std::move(source);
        desc.ownerMount = context.mount;
        desc.animation  = animation;
        return context.ui.bind(context.surface, desc);
    }

    void UiStackWidget::build(UiWidgetContext& context, UiHandle parent, const UiStackDesc& desc)
    {
        rootHandle                = context.ui.createNode(context.surface, UiNodeType::Container, parent);
        UiLayoutSpec layout       = desc.layout;
        layout.layoutMode         = UiLayoutMode::Stack;
        layout.stackAxis          = desc.axis;
        layout.mainAxisAlignment  = desc.mainAxisAlignment;
        layout.crossAxisAlignment = desc.crossAxisAlignment;
        layout.gap                = desc.gap;
        if (!desc.gapMetric.empty())
        {
            const UiTheme* theme = context.ui.theme(context.surface);
            if (theme != nullptr)
                layout.gap = theme->metricOr(desc.gapMetric, desc.gap);
        }
        context.ui.setLayout(context.surface, rootHandle, layout);
        setWidgetState(context, rootHandle, desc.visible, true, false);
    }

    void UiStackWidget::setVisible(UiWidgetContext& context, bool visible)
    {
        setWidgetState(context, rootHandle, visible, visible, false);
    }

    void UiSpacerWidget::build(UiWidgetContext& context, UiHandle parent, const UiSpacerDesc& desc)
    {
        rootHandle = context.ui.createNode(context.surface, UiNodeType::Container, parent);
        context.ui.setLayout(context.surface, rootHandle, desc.layout);
        setWidgetState(context, rootHandle, desc.visible, true, false);
    }

    void UiSpacerWidget::setVisible(UiWidgetContext& context, bool visible)
    {
        setWidgetState(context, rootHandle, visible, visible, false);
    }

    void UiSeparatorWidget::build(UiWidgetContext& context, UiHandle parent, const UiSeparatorDesc& desc)
    {
        rootHandle = context.ui.createNode(context.surface, UiNodeType::Rect, parent);
        context.ui.setLayout(context.surface, rootHandle, desc.layout);
        setWidgetState(context, rootHandle, desc.visible, false, false);
        if (!desc.styleClass.empty())
            context.ui.setStyleClass(context.surface, rootHandle, desc.styleClass);
        context.ui.setPayload(context.surface, rootHandle, UiRectData{});
    }

    void UiSeparatorWidget::setVisible(UiWidgetContext& context, bool visible)
    {
        setWidgetState(context, rootHandle, visible, false, false);
    }

    void UiScrollViewWidget::build(UiWidgetContext& context, UiHandle parent, const UiScrollViewDesc& desc)
    {
        rootHandle           = context.ui.createNode(context.surface, UiNodeType::Container, parent);
        UiLayoutSpec layout  = desc.layout;
        layout.layoutMode    = UiLayoutMode::Scroll;
        layout.clipMode      = UiClipMode::ClipChildren;
        layout.contentOffset = desc.contentOffset;
        context.ui.setLayout(context.surface, rootHandle, layout);
        wheelStepPixels = desc.wheelStepPixels;
        if (wheelStepPixels > 0.0f)
        {
            UiContainerData container;
            container.verticalScroll.emplace().indicatorColor = desc.indicatorColor;
            context.ui.setPayload(context.surface, rootHandle, container);
        }
        setVisible(context, desc.visible);
    }

    void UiScrollViewWidget::setVisible(UiWidgetContext& context, bool visible)
    {
        setWidgetState(context, rootHandle, visible, visible, visible && wheelStepPixels > 0.0f);
    }

    void UiScrollViewWidget::setContentOffset(UiWidgetContext& context, UiVec2 offset)
    {
        if (rootHandle == UI_INVALID_HANDLE)
            return;

        const UiNode* node = context.ui.findNode(context.surface, rootHandle);
        if (node == nullptr)
            return;

        UiLayoutSpec layout  = node->layout;
        layout.contentOffset = offset;
        context.ui.setLayout(context.surface, rootHandle, layout);
        if (wheelStepPixels > 0.0f)
        {
            auto container                          = std::get<UiContainerData>(node->payload);
            container.verticalScroll->pendingPixels = 0.0f;
            container.verticalScroll->revealTarget  = UI_INVALID_HANDLE;
            context.ui.setPayload(context.surface, rootHandle, container);
        }
    }

    void UiScrollViewWidget::reveal(UiWidgetContext& context, UiHandle descendant)
    {
        if (wheelStepPixels <= 0.0f || !context.document.isDescendantOf(descendant, rootHandle))
            return;

        auto container = std::get<UiContainerData>(context.document.findNode(rootHandle)->payload);
        container.verticalScroll->revealTarget = descendant;
        context.ui.setPayload(context.surface, rootHandle, container);
    }

    void UiScrollViewWidget::onEvent(UiWidgetContext& context, UiEvent& event)
    {
        if (wheelStepPixels <= 0.0f || event.consumed || event.phase != UiEventPhase::Target || !contains(event))
            return;

        if (event.type == UiEventType::NavigationMove || event.type == UiEventType::NavigationAdjust ||
            event.type == UiEventType::TextInput || event.type == UiEventType::KeyDown)
            reveal(context, event.target);
        else if (event.type == UiEventType::NavigationSubmit)
        {
            // A wheel gesture can move the keyboard target out of sight.
            const auto&   layout = context.document.findNode(event.target)->computedLayout;
            const UiRect& row    = layout.bounds;
            const UiRect& clip   = layout.clipRect;
            if (row.y + row.height <= clip.y || row.y >= clip.y + clip.height)
            {
                reveal(context, event.target);
                event.consume();
            }
        }
        else if (event.type == UiEventType::PointerWheel && event.scrollY != 0.0f)
        {
            const auto* node      = context.document.findNode(rootHandle);
            auto        container = std::get<UiContainerData>(node->payload);
            if (container.verticalScroll->contentHeight <= node->computedLayout.contentRect.height)
                return;

            container.verticalScroll->revealTarget = UI_INVALID_HANDLE;
            container.verticalScroll->pendingPixels += event.scrollY * wheelStepPixels;
            context.ui.setPayload(context.surface, rootHandle, container);
            event.consume();
        }
    }

    void UiRadialProgressWidget::build(UiWidgetContext& context, UiHandle parent, const UiRadialProgressDesc& desc)
    {
        rootHandle = context.ui.createNode(context.surface, UiNodeType::Circle, parent);
        context.ui.setLayout(context.surface, rootHandle, desc.layout);
        setVisible(context, desc.visible);

        UiCircleData ring;
        ring.fitInside = true;
        ring.segments  = 96;
        ring.color     = {0, 0, 0, 0};
        ring.stroke    = {
            desc.fillColor, desc.trackColor, desc.widthPixels, std::clamp(desc.value, 0.0f, 1.0f), desc.clockwise};
        context.ui.setPayload(context.surface, rootHandle, ring);

        UiSemanticDesc semantic;
        semantic.role       = UiSemanticRole::ProgressBar;
        semantic.name       = desc.accessibilityName;
        semantic.ownerMount = context.mount;
        semantic.hasRange   = true;
        semantic.rangeValue = ring.stroke.fraction;
        semantic.value      = std::to_string(ring.stroke.fraction);
        context.ui.setSemantics(context.surface, rootHandle, semantic);
    }

    void UiRadialProgressWidget::setVisible(UiWidgetContext& context, bool visible)
    {
        setWidgetState(context, rootHandle, visible, false, false);
    }

    void UiRadialProgressWidget::setValue(UiWidgetContext& context, float value)
    {
        const auto* node = context.document.findNode(rootHandle);
        if (!node)
            return;
        auto ring = std::get<UiCircleData>(node->payload);
        value     = std::clamp(value, 0.0f, 1.0f);
        if (ring.stroke.fraction == value)
            return;
        ring.stroke.fraction = value;
        context.ui.setPayload(context.surface, rootHandle, ring);
        context.ui.accessibilityManager(context.surface)
            ->applyBindingValue(context.document, rootHandle, UiBindableProperty::Progress, UiBindingValue{value});
    }

    void UiProgressBarWidget::build(UiWidgetContext& context, UiHandle parent, const UiProgressBarDesc& desc)
    {
        progressDesc = desc;
        rootHandle   = context.ui.createNode(context.surface, UiNodeType::Rect, parent);
        context.ui.setLayout(context.surface, rootHandle, desc.layout);
        setWidgetState(context, rootHandle, desc.visible, false, false);
        if (!desc.trackStyleClass.empty())
            context.ui.setStyleClass(context.surface, rootHandle, desc.trackStyleClass);
        context.ui.setPayload(context.surface, rootHandle, UiRectData{});

        fillHandle = context.ui.createNode(context.surface, UiNodeType::Rect, rootHandle);
        setWidgetState(context, fillHandle, desc.visible, false, false);
        if (!desc.fillStyleClass.empty())
            context.ui.setStyleClass(context.surface, fillHandle, desc.fillStyleClass);
        context.ui.setPayload(context.surface, fillHandle, UiRectData{});
        setValue(context, desc.value);
        applySemantics(context);
    }

    UiHandle UiProgressBarWidget::fill() const
    {
        return fillHandle;
    }

    void UiProgressBarWidget::setVisible(UiWidgetContext& context, bool visible)
    {
        setWidgetState(context, rootHandle, visible, false, false);
        setWidgetState(context, fillHandle, visible, false, false);
    }

    void UiProgressBarWidget::setValue(UiWidgetContext& context, float value)
    {
        progressDesc.value = std::clamp(value, 0.0f, 1.0f);

        UiLayoutSpec fill = fillLayout();
        fill.anchorMax    = {progressDesc.value, 1.0f};
        context.ui.setLayout(context.surface, fillHandle, fill);
        applySemantics(context);
    }

    UiBindingId UiProgressBarWidget::bindValue(UiWidgetContext&                 context,
                                               UiBindingSource                  source,
                                               std::optional<UiAnimationTiming> animation)
    {
        UiBindingDesc desc;
        desc.target              = fillHandle;
        desc.property            = UiBindableProperty::Progress;
        desc.source              = std::move(source);
        desc.ownerMount          = context.mount;
        desc.animation           = animation;
        desc.accessibilityTarget = rootHandle;
        return context.ui.bind(context.surface, desc);
    }

    void UiProgressBarWidget::destroy(UiWidgetContext& context)
    {
        UiWidget::destroy(context);
        fillHandle = UI_INVALID_HANDLE;
    }

    void UiProgressBarWidget::applySemantics(UiWidgetContext& context)
    {
        if (rootHandle == UI_INVALID_HANDLE)
            return;

        UiSemanticDesc semantic;
        semantic.role        = UiSemanticRole::ProgressBar;
        semantic.name        = progressDesc.accessibilityName;
        semantic.description = progressDesc.accessibilityDescription;
        semantic.hint        = progressDesc.accessibilityHint;
        semantic.value       = std::to_string(progressDesc.value);
        semantic.liveRegion  = progressDesc.liveRegion;
        semantic.ownerMount  = context.mount;
        semantic.hasRange    = true;
        semantic.rangeMin    = 0.0f;
        semantic.rangeMax    = 1.0f;
        semantic.rangeValue  = progressDesc.value;
        context.ui.setSemantics(context.surface, rootHandle, semantic);
    }

    UiWidget::~UiWidget() = default;

    UiHandle UiWidget::root() const
    {
        return rootHandle;
    }

    bool UiWidget::valid() const
    {
        return rootHandle != UI_INVALID_HANDLE;
    }

    void UiWidget::destroy(UiWidgetContext& context)
    {
        if (rootHandle != UI_INVALID_HANDLE)
            context.ui.removeNode(context.surface, rootHandle);
        rootHandle = UI_INVALID_HANDLE;
    }

    void UiWidget::onEvent(UiWidgetContext& /*context*/, UiEvent& /*event*/) {}

    bool UiWidget::contains(const UiEvent& event) const
    {
        return eventTargetsHandle(event, rootHandle);
    }

} // namespace gts::ui
