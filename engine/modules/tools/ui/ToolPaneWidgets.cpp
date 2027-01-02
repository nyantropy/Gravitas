#include "ToolPaneWidgets.h"
#include <cmath>
#include <algorithm>
#include <optional>
#include <span>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>
#include "EngineToolUiHelpers.h"
#include "ToolTheme.h"
#include "UiWidget.h"
#include "UiSurfaceMetrics.h"

namespace gts::tools
{
    gts::ui::UiDropdownDesc toolDropdown(BitmapFont* font, const std::string& caption, const UiLayoutSpec& layout)
    {
        gts::ui::UiDropdownDesc desc;
        desc.button                   = toolButton(font, "", layout, ToolTheme::bodyTextScale, UiHorizontalAlign::Left);
        desc.button.accessibilityName = caption;
        desc.button.labelLayout.anchorMin.x = 0.07f;
        desc.background.color               = ToolTheme::inputBackground;
        desc.background.borderColor         = ToolTheme::border;
        desc.background.borderThickness     = ToolTheme::panelBorderWidth;
        desc.background.cornerRadius        = ToolTheme::controlRadius;
        desc.hover                          = ToolTheme::buttonHover;
        desc.selected                       = ToolTheme::rowSelected;
        desc.focus                          = ToolTheme::focus;
        return desc;
    }

    gts::ui::UiLabelDesc toolLabel(BitmapFont*         font,
                                   const std::string&  text,
                                   const UiLayoutSpec& layout,
                                   UiColor             color,
                                   float               fontSizePixels,
                                   UiHorizontalAlign   align,
                                   int                 maxLines)
    {
        gts::ui::UiLabelDesc desc;
        desc.layout = layout;
        desc.text   = text;
        desc.font   = font;
        desc.styleClass.clear();
        desc.color           = color;
        desc.fontSizePixels  = fontSizePixels;
        desc.lineHeight      = 1.08f;
        desc.letterSpacing   = 0.0f;
        desc.horizontalAlign = align;
        desc.verticalAlign   = UiVerticalAlign::Middle;
        desc.wrapMode        = UiTextWrapMode::Word;
        desc.maxLines        = maxLines;
        return desc;
    }

    gts::ui::UiButtonDesc toolButton(BitmapFont*         font,
                                     const std::string&  text,
                                     const UiLayoutSpec& layout,
                                     float               fontSizePixels,
                                     UiHorizontalAlign   align)
    {
        gts::ui::UiButtonDesc desc;
        desc.layout = layout;
        desc.text   = text;
        desc.font   = font;
        desc.styleClass.clear();
        desc.labelStyleClass.clear();
        desc.textColor       = ToolTheme::text;
        desc.fontSizePixels  = fontSizePixels;
        desc.lineHeight      = 1.06f;
        desc.letterSpacing   = 0.0f;
        desc.horizontalAlign = align;
        desc.verticalAlign   = UiVerticalAlign::Middle;
        desc.wrapMode        = UiTextWrapMode::Word;
        desc.maxLines        = 2;
        return desc;
    }

    void styleToolField(gts::ui::UiWidgetContext& context, const gts::ui::UiTextFieldWidget& field, bool invalid)
    {
        static constexpr gts::ui::UiTextFieldStyle style{.background  = {.color           = ToolTheme::inputBackground,
                                                                         .borderColor     = ToolTheme::borderSubtle,
                                                                         .borderThickness = ToolTheme::panelBorderWidth,
                                                                         .cornerRadius    = ToolTheme::controlRadius,
                                                                         .usePixelMetrics = true},
                                                         .hoverFill   = ToolTheme::inputHover,
                                                         .editingFill = ToolTheme::inputActive,
                                                         .focusBorder = ToolTheme::focus,
                                                         .invalidBorder = ToolTheme::error,
                                                         .focusWidth    = DefaultEditorTheme.borders.focusWidth};
        field.applyStyle(context, style, invalid);
    }

    ToolButtonStyle commandButtonStyle(const ToolCommand& command)
    {
        switch (command.type)
        {
        case ToolCommandType::EditCollider:
            if (const auto* action = std::get_if<ColliderAction>(&command.collider))
            {
                if (*action == ColliderAction::Remove)
                    return ToolButtonStyle::Delete;
                if (*action == ColliderAction::Duplicate)
                    return ToolButtonStyle::Add;
            }
            if (const auto* geometry = std::get_if<ColliderGeometry>(&command.collider); geometry && geometry->add)
                return ToolButtonStyle::Add;
            return ToolButtonStyle::Change;
        case ToolCommandType::RequestCreate:
            return command.target.purpose == CreatePurpose::Reimport ? ToolButtonStyle::Change : ToolButtonStyle::Add;
        case ToolCommandType::AddNode:
        case ToolCommandType::AddEmitter:
        case ToolCommandType::DuplicateEmitter:
        case ToolCommandType::AttachEffect:
        case ToolCommandType::NewAppearance:
        case ToolCommandType::DuplicateAppearance:
        case ToolCommandType::SaveParticleEffectAs:
        case ToolCommandType::SaveModelAs:
            return ToolButtonStyle::Add;
        case ToolCommandType::RemoveEmitter:
        case ToolCommandType::RemoveNode:
        case ToolCommandType::DeleteAppearance:
        case ToolCommandType::CloseDocument:
            return ToolButtonStyle::Delete;
        case ToolCommandType::OpenParticleEffect:
        case ToolCommandType::SelectAsset:
        case ToolCommandType::EditPrefab:
        case ToolCommandType::ShowAssetCloth:
        case ToolCommandType::FrameSelection:
        case ToolCommandType::SetAssetClothView:
        case ToolCommandType::ShiftAssetCloth:
        case ToolCommandType::ResetAssetCloth:
            return ToolButtonStyle::Inspect;
        default:
            return ToolButtonStyle::Change;
        }
    }

    gts::ui::UiButtonStyle toolButtonStyle(ToolButtonStyle style, bool warning)
    {
        gts::ui::UiButtonStyle palette{.normal    = {ToolTheme::button, ToolTheme::mutedText, ToolTheme::borderSubtle},
                                       .active    = {ToolTheme::buttonActive, ToolTheme::text, ToolTheme::accent},
                                       .hoverFill = ToolTheme::buttonHover,
                                       .pressedFill   = ToolTheme::buttonPressed,
                                       .disabledFill  = ToolTheme::disabled,
                                       .disabledText  = ToolTheme::disabledText,
                                       .highlightText = ToolTheme::text,
                                       .focusBorder   = ToolTheme::focus,
                                       .focusBackdrop = ToolTheme::paneBackground,
                                       .borderWidth   = ToolTheme::panelBorderWidth,
                                       .focusWidth    = DefaultEditorTheme.borders.focusWidth,
                                       .cornerRadius  = ToolTheme::controlRadius};

        if (style == ToolButtonStyle::Row || style == ToolButtonStyle::MenuItem || style == ToolButtonStyle::Section)
        {
            palette.normal.fill = ToolTheme::rowBackground;
            if (style == ToolButtonStyle::Section)
                palette.normal.text = ToolTheme::focus;
            palette.active.fill  = ToolTheme::rowSelected;
            palette.active.text  = ToolTheme::focus;
            palette.hoverFill    = style == ToolButtonStyle::MenuItem ? ToolTheme::rowSelected : ToolTheme::rowHover;
            palette.cornerRadius = ToolTheme::rowRadius;
            palette.borderWidth  = 0.0f;
        }
        else if (style == ToolButtonStyle::Tab)
        {
            palette.normal.fill  = ToolTheme::barBackground;
            palette.active.fill  = ToolTheme::viewportBar;
            palette.cornerRadius = 0.0f;
            palette.borderWidth  = 0.0f;
        }
        if (style == ToolButtonStyle::Inspect || style == ToolButtonStyle::Add || style == ToolButtonStyle::Change ||
            style == ToolButtonStyle::Delete)
        {
            const UiColor accent = style == ToolButtonStyle::Inspect  ? ToolTheme::inspectAction
                                   : style == ToolButtonStyle::Add    ? ToolTheme::addAction
                                   : style == ToolButtonStyle::Delete ? ToolTheme::deleteAction
                                                                      : ToolTheme::changeAction;
            const auto    tint   = [accent](UiColor base, float amount)
            {
                return UiColor{std::lerp(base.r, accent.r, amount),
                               std::lerp(base.g, accent.g, amount),
                               std::lerp(base.b, accent.b, amount),
                               base.a};
            };
            palette.normal = {
                tint(ToolTheme::paneBackground, .12f), tint(ToolTheme::text, .53f), tint(ToolTheme::border, .68f)};
            palette.active      = {tint(ToolTheme::paneBackground, .24f), ToolTheme::text, accent};
            palette.hoverFill   = tint(ToolTheme::paneBackground, .26f);
            palette.pressedFill = tint(ToolTheme::paneBackground, .36f);
        }
        if (warning)
        {
            palette.normal.text   = ToolTheme::warning;
            palette.active.text   = ToolTheme::warning;
            palette.highlightText = ToolTheme::warning;
        }
        return palette;
    }

    void syncToolButton(gts::ui::UiWidgetContext& context,
                        gts::ui::UiButtonWidget&  widget,
                        bool                      visible,
                        const std::string&        text,
                        bool                      enabled,
                        bool                      active,
                        ToolButtonStyle           style,
                        bool                      warning)
    {
        widget.sync(context, text, {visible, enabled, active}, toolButtonStyle(style, warning));
    }

    gts::ui::UiContextMenuStyle toolMenuStyle(BitmapFont* font)
    {
        UiRectData panel;
        panel.color           = ToolTheme::viewportOverlay;
        panel.borderColor     = ToolTheme::border;
        panel.borderThickness = ToolTheme::panelBorderWidth;
        panel.cornerRadius    = ToolTheme::overlayRadius;
        panel.usePixelMetrics = true;
        return {panel, toolButtonStyle(ToolButtonStyle::MenuItem), font, ToolTheme::bodyTextScale};
    }

    UiHandle dockRow(gts::ui::UiWidgetContext& context, UiHandle parent, UiDockEdge edge, float height)
    {
        const auto   row = context.ui.createNode(context.surface, UiNodeType::Container, parent);
        UiLayoutSpec layout;
        layout.dock                        = edge;
        layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, height};
        context.ui.setLayout(context.surface, row, layout);
        gts::ui::setWidgetState(context, row, true, true, false);
        return row;
    }

    void ToolIconButton::build(gts::ui::UiWidgetContext& context,
                               UiHandle                  parent,
                               BitmapFont*               font,
                               const UiLayoutSpec&       layout,
                               const std::string&        label,
                               const std::string&        icon)
    {
        caption = label;
        symbol  = icon;
        gts::ui::UiPanelDesc panel;
        panel.visible = false;
        panel.styleClass.clear();
        tooltip.build(context, context.ui.floatingRoot(context.surface), panel);
        toolui::setSurfacePayload(context.ui, context.surface, tooltip.root(), toolui::SurfaceRole::Overlay);
        gts::ui::UiLabelWidget title;
        title.build(context,
                    tooltip.content(),
                    toolLabel(font,
                              label,
                              gts::ui::fillLayout(),
                              ToolTheme::text,
                              ToolTheme::bodyTextScale,
                              UiHorizontalAlign::Center));
        auto desc              = toolButton(font, label, layout, ToolTheme::buttonTextScale);
        desc.accessibilityName = label;
        desc.tooltip           = tooltip.root();
        button.build(context, parent, desc);
        auto bounds                            = gts::ui::fillLayout();
        bounds.constraints.preferredWidth      = {UiLayoutUnit::Pixels, 20};
        bounds.constraints.preferredHeight     = {UiLayoutUnit::Pixels, 20};
        bounds.constraints.horizontalAlignment = UiLayoutAlignment::Center;
        bounds.constraints.verticalAlignment   = UiLayoutAlignment::Center;
        image.build(context, button.root(), bounds);
    }

    void ToolIconButton::sync(gts::ui::UiWidgetContext& context, bool visible, bool selected)
    {
        const auto& metrics = context.document.surfaceMetrics();
        context.ui.syncTooltip(
            context.surface, tooltip.root(), {metrics.normalizedWidth(150), metrics.normalizedHeight(30)});
        syncToolButton(context, button, visible, caption, true, selected);
        gts::ui::setWidgetState(context, button.label(), false, false, false);
        const auto& text = *context.document.findNode(button.label());
        image.sync(context, symbol, context.document.resolveTextData(text, context.ui.theme(context.surface)).color);
    }

    void ToolIconButton::destroy(gts::ui::UiWidgetContext& context)
    {
        tooltip.destroy(context);
        button.destroy(context);
    }

    void ToolSearchField::build(gts::ui::UiWidgetContext& context,
                                UiHandle                  parent,
                                BitmapFont*               font,
                                const std::string&        prompt,
                                const UiLayoutSpec&       placement)
    {
        row = context.ui.createNode(context.surface, UiNodeType::Container, parent);
        context.ui.setLayout(context.surface, row, placement);
        auto layout                          = gts::ui::fillLayout();
        layout.constraints.verticalAlignment = UiLayoutAlignment::Center;
        layout.constraints.preferredHeight   = {UiLayoutUnit::Pixels, ToolListSectionDesc{}.rowHeightPixels};
        auto desc                            = toolButton(font, prompt, layout, ToolTheme::bodyTextScale);
        desc.accessibilityName               = prompt;
        field.build(context, row, desc);
        layout.constraints.preferredWidth      = {UiLayoutUnit::Pixels, 28};
        layout.constraints.horizontalAlignment = UiLayoutAlignment::End;
        clear.build(context, row, font, layout, "Clear search", "common/clear");
    }

    void ToolSearchField::sync(gts::ui::UiWidgetContext& context, const std::string& value, bool visible)
    {
        gts::ui::setWidgetState(context, row, visible, visible, false);
        clear.sync(context, visible && !value.empty());
        if (!visible)
            return;
        auto layout        = context.document.findNode(field.root())->layout;
        layout.offsetMax.x = value.empty() ? 0.f : -context.document.surfaceMetrics().normalizedWidth(29);
        context.ui.setLayout(context.surface, field.root(), layout);
        field.sync(context, value);
        styleToolField(context, field);
    }

    void ToolSearchField::onEvent(gts::ui::UiWidgetContext& context,
                                  UiEvent&                  event,
                                  ToolCommandQueue&         commands,
                                  ToolCommandType           type)
    {
        field.onEvent(context, event);
        if (field.consumeTextChanged())
        {
            ToolCommand command(type);
            command.value = field.text();
            commands.push(std::move(command));
            return;
        }
        clear.button.onEvent(context, event);
        if (clear.button.consumePressed())
            commands.push(type);
    }

    void ToolSearchField::destroy(gts::ui::UiWidgetContext& context)
    {
        clear.destroy(context);
        field.destroy(context);
    }

    void ToolSelectableRow::build(gts::ui::UiWidgetContext& context,
                                  UiHandle                  parent,
                                  BitmapFont*               inFont,
                                  const UiLayoutSpec&       layout,
                                  float                     fontSizePixels)
    {
        font              = inFont;
        auto desc         = toolButton(font, "--", layout, fontSizePixels, UiHorizontalAlign::Left);
        desc.semanticRole = UiSemanticRole::ListItem;
        desc.labelLayout  = toolui::rect(0.03f, 0.0f, 0.94f, 1.0f);
        if (layout.constraints.preferredHeight.unit == UiLayoutUnit::Content)
        {
            desc.labelLayout.constraints.preferredHeight   = {UiLayoutUnit::Content, 0.0f};
            desc.labelLayout.constraints.verticalAlignment = UiLayoutAlignment::Center;
            desc.maxLines                                  = 0;
        }
        row.build(context, parent, desc);
    }

    void ToolSelectableRow::sync(gts::ui::UiWidgetContext& context, const ToolSelectableRowData& data)
    {
        if (data.entity != INVALID_ENTITY)
        {
            UiDragSourceDesc drag;
            drag.enabled       = !data.nodeName.empty() && !data.documentRoot;
            drag.payload.type  = "hierarchy.node";
            drag.payload.id    = data.entity.id;
            drag.payload.label = data.nodeName;
            context.ui.registerDragSource(context.surface, row.root(), drag);
            UiDropTargetDesc drop;
            drop.enabled              = !data.nodeName.empty();
            drop.acceptedPayloadTypes = {"hierarchy.node"};
            context.ui.registerDropTarget(context.surface, row.root(), drop);
        }
        if (data.kind != ObjectKind::None)
        {
            const float indent                  = 0.06f * static_cast<float>(std::min<size_t>(data.depth, 6));
            auto        label                   = toolui::rect(indent + 0.19f, 0, 0.78f - indent, 1);
            label.constraints.preferredHeight   = {UiLayoutUnit::Content, 0};
            label.constraints.verticalAlignment = UiLayoutAlignment::Center;
            context.ui.setLayout(context.surface, row.label(), label);

            auto layout                          = toolui::rect(indent + 0.094f, 0, 0.08f, 1);
            layout.constraints.preferredHeight   = {UiLayoutUnit::Pixels, 20};
            layout.constraints.verticalAlignment = UiLayoutAlignment::Center;
            if (!icon.valid())
                icon.build(context, row.root(), layout);
            else
                context.ui.setLayout(context.surface, icon.root(), layout);
            switch (data.kind)
            {
            case ObjectKind::Prefab:
                icon.sync(context, "objects/prefab", ToolTheme::focus);
                break;
            case ObjectKind::Actor:
                icon.sync(context, "objects/actor", ToolTheme::curveViolet);
                break;
            case ObjectKind::Grid:
                icon.sync(context, "objects/grid", ToolTheme::curveGreen);
                break;
            case ObjectKind::GridElement:
                icon.sync(context, data.expandable ? "objects/generated" : "objects/grid", ToolTheme::iconMuted);
                break;
            case ObjectKind::Group:
                icon.sync(context, "objects/folder", ToolTheme::curveYellow);
                break;
            case ObjectKind::Mesh:
                icon.sync(context, "objects/cube", ToolTheme::icon);
                break;
            case ObjectKind::WaterSurface:
                icon.sync(context, "objects/watersurface", ToolTheme::focus);
                break;
            case ObjectKind::Watercourse:
                icon.sync(context, "objects/watercourse", ToolTheme::focus);
                break;
            case ObjectKind::Waterfall:
                icon.sync(context, "objects/waterfall", ToolTheme::focus);
                break;
            case ObjectKind::Terrain:
                icon.sync(context, "objects/terrain", ToolTheme::curveGreen);
                break;
            case ObjectKind::Light:
                icon.sync(context, "objects/light", ToolTheme::curveYellow);
                break;
            case ObjectKind::Effect:
                icon.sync(context, "objects/effect", ToolTheme::curveViolet);
                break;
            case ObjectKind::Generated:
                icon.sync(context, "objects/generated", ToolTheme::iconMuted);
                break;
            case ObjectKind::None:
                break;
            }
        }
        else if (icon.valid())
        {
            icon.destroy(context);
            auto label                          = toolui::rect(0.03f, 0, 0.94f, 1);
            label.constraints.preferredHeight   = {UiLayoutUnit::Content, 0};
            label.constraints.verticalAlignment = UiLayoutAlignment::Center;
            context.ui.setLayout(context.surface, row.label(), label);
        }
        if (data.expandable)
        {
            const float indent = 0.06f * static_cast<float>(std::min<size_t>(data.depth, 6));
            const auto  layout = toolui::rect(indent, 0, 0.094f, 1);
            if (!disclosure.valid())
            {
                auto desc = toolButton(font, "", layout, ToolTheme::bodyTextScale);
                disclosure.build(context, row.root(), desc, gts::ui::UiDisclosureStyle::Tree);
                gts::ui::setWidgetState(context, disclosure.label(), false, false, false);
            }
            else
                context.ui.setLayout(context.surface, disclosure.root(), layout);
            syncToolButton(context,
                           disclosure,
                           true,
                           (data.expanded ? "Collapse " : "Expand ") + data.primary,
                           true,
                           false,
                           ToolButtonStyle::Row);
            disclosure.sync(context, data.expanded);
        }
        else if (disclosure.valid())
            disclosure.destroy(context);
        std::string caption = data.primary.empty() ? data.id : data.primary;
        if (!data.secondary.empty())
            caption += "  " + data.secondary;
        syncToolButton(context, row, true, caption, true, data.selected, ToolButtonStyle::Row, data.warning);
    }

    void ToolSelectableRow::onEvent(gts::ui::UiWidgetContext& context, UiEvent& event)
    {
        if (disclosure.valid() && disclosure.contains(event))
            disclosure.onEvent(context, event);
        else
            row.onEvent(context, event);
    }

    bool ToolSelectableRow::consumeToggle()
    {
        return disclosure.consumePressed();
    }

    bool ToolSelectableRow::consumePressed()
    {
        return row.consumePressed();
    }

    UiHandle ToolSelectableRow::root() const
    {
        return row.root();
    }

    void ToolSelectableRow::destroy(gts::ui::UiWidgetContext& context)
    {
        if (icon.valid())
            icon.destroy(context);
        if (disclosure.valid())
            disclosure.destroy(context);
        row.destroy(context);
    }

    void ToolListSection::build(gts::ui::UiWidgetContext&  context,
                                UiHandle                   parent,
                                BitmapFont*                inFont,
                                const ToolListSectionDesc& desc)
    {
        font              = inFont;
        rowTextScale      = desc.rowTextScale;
        section           = context.ui.createNode(context.surface, UiNodeType::Container, parent);
        auto layout       = desc.stackLayout;
        layout.layoutMode = UiLayoutMode::Dock;
        context.ui.setLayout(context.surface, section, layout);
        gts::ui::setWidgetState(context, section, true, true, false);

        gts::ui::UiStackDesc heading;
        heading.layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, desc.headerHeightPixels};
        heading.layout.dock                        = UiDockEdge::Top;
        heading.axis                               = UiLayoutAxis::Horizontal;
        headerRow.build(context, section, heading);
        UiLayoutSpec labelLayout;
        labelLayout.constraints.grow = 1.0f;
        header.build(
            context, headerRow.root(), toolLabel(font, desc.title, labelLayout, ToolTheme::text, desc.headerScale));
        count.build(
            context,
            headerRow.root(),
            toolLabel(
                font, "0", labelLayout, ToolTheme::mutedText, ToolTheme::bodyTextScale, UiHorizontalAlign::Right));

        gts::ui::UiScrollViewDesc viewport;
        viewport.wheelStepPixels = desc.rowHeightPixels + DefaultEditorTheme.spacing.rowGapPixels;
        viewport.indicatorColor  = ToolTheme::mutedText;
        scroll.build(context, section, viewport);
        rowLayout.constraints.minHeight       = {UiLayoutUnit::Pixels, desc.rowHeightPixels};
        rowLayout.constraints.preferredHeight = {UiLayoutUnit::Content, 0.0f};

        gts::ui::UiStackDesc stack;
        stack.layout                = gts::ui::fillLayout();
        stack.layout.stackGapPixels = DefaultEditorTheme.spacing.rowGapPixels;
        rowStack.build(context, scroll.root(), stack);
    }

    void ToolListSection::sync(gts::ui::UiWidgetContext&                 context,
                               const std::vector<ToolSelectableRowData>& rowData,
                               const std::string&                        title,
                               std::optional<size_t>                     total)
    {
        if (!title.empty())
            header.setText(context, title);
        count.setText(context, std::to_string(total.value_or(rowData.size())));
        while (rows.size() < rowData.size())
            rows.emplace_back().build(context, rowStack.root(), font, rowLayout, rowTextScale);
        while (rows.size() > rowData.size())
        {
            rows.back().destroy(context);
            rows.pop_back();
        }

        UiHandle active = UI_INVALID_HANDLE;
        for (size_t i = 0; i < rows.size(); ++i)
        {
            rows[i].sync(context, rowData[i]);
            if (rowData[i].selected)
                active = rows[i].root();
        }
        if (active != selected)
            scroll.reveal(context, active);
        selected = active;
    }

    void ToolListSection::onEvent(gts::ui::UiWidgetContext& context, UiEvent& event)
    {
        scroll.onEvent(context, event);
        if (event.consumed || !gts::ui::eventTargetsHandle(event, section))
            return;
        for (ToolSelectableRow& row : rows)
            row.onEvent(context, event);
    }

    std::optional<size_t> ToolListSection::rowAt(const UiDocument& document, UiHandle target) const
    {
        for (size_t i = 0; i < rows.size(); ++i)
            if (target == rows[i].root() || document.isDescendantOf(target, rows[i].root()))
                return i;
        return std::nullopt;
    }

    bool ToolListSection::consumeRowPressed(size_t& index)
    {
        for (size_t i = 0; i < rows.size(); ++i)
        {
            if (rows[i].consumePressed())
            {
                index = i;
                return true;
            }
        }
        return false;
    }

    bool ToolListSection::consumeToggle(size_t& index)
    {
        for (size_t i = 0; i < rows.size(); ++i)
        {
            if (rows[i].consumeToggle())
            {
                index = i;
                return true;
            }
        }
        return false;
    }

    void ToolListSection::destroy(gts::ui::UiWidgetContext& context)
    {
        for (ToolSelectableRow& row : rows)
            row.destroy(context);
        rows.clear();
        header.destroy(context);
        count.destroy(context);
        headerRow.destroy(context);
        rowStack.destroy(context);
        scroll.destroy(context);
        context.ui.removeNode(context.surface, section);
        section  = UI_INVALID_HANDLE;
        selected = UI_INVALID_HANDLE;
    }
    void ToolToolbarRow::build(gts::ui::UiWidgetContext&              context,
                               UiHandle                               parent,
                               BitmapFont*                            font,
                               std::span<const ToolToolbarButtonSlot> slots,
                               float                                  fontSizePixels)
    {
        buttons.resize(slots.size());
        for (size_t i = 0; i < buttons.size(); ++i)
        {
            buttons[i].build(
                context, parent, toolButton(font, slots[i].text, slots[i].layout, fontSizePixels, slots[i].align));
        }
    }

    void ToolToolbarRow::sync(gts::ui::UiWidgetContext& context,
                              size_t                    index,
                              bool                      visible,
                              const std::string&        text,
                              bool                      enabled,
                              bool                      active,
                              ToolButtonStyle           style)
    {
        if (index >= buttons.size())
            return;
        syncToolButton(context, buttons[index], visible, text, enabled, active, style);
    }

    void ToolToolbarRow::onEvent(gts::ui::UiWidgetContext& context, UiEvent& event)
    {
        for (gts::ui::UiButtonWidget& button : buttons)
            button.onEvent(context, event);
    }

    bool ToolToolbarRow::consumePressed(size_t index)
    {
        return index < buttons.size() && buttons[index].consumePressed();
    }

    void ToolToolbarRow::destroy(gts::ui::UiWidgetContext& context)
    {
        for (gts::ui::UiButtonWidget& button : buttons)
            button.destroy(context);
    }
} // namespace gts::tools
