#include "ToolCommandDialog.h"

#include <utility>
#include "GtsKey.h"
#include "ToolPaneWidgets.h"
#include "UiModalManager.h"

namespace gts::tools
{
    void ToolCommandDialog::open(gts::ui::UiWidgetContext&    context,
                                 BitmapFont*                  font,
                                 ToolCommand                  command,
                                 const ToolCommandDialogDesc& spec)
    {
        pending             = std::move(command);
        confirmText         = spec.confirm;
        const bool hasField = !spec.field.empty();
        overlay             = context.ui.createNode(context.surface, UiNodeType::Rect, context.compositionRoot);
        context.ui.setLayout(context.surface, overlay, gts::ui::fillLayout());
        toolui::setRectPayload(context.ui, context.surface, overlay, {0, 0, 0, 0.48f});
        gts::ui::setWidgetState(context, overlay, true, true, true);
        const auto panel                    = context.ui.createNode(context.surface, UiNodeType::Rect, overlay);
        auto       box                      = gts::ui::fillLayout();
        box.constraints.horizontalAlignment = UiLayoutAlignment::Center;
        box.constraints.verticalAlignment   = UiLayoutAlignment::Center;
        box.constraints.preferredWidth      = {UiLayoutUnit::Pixels, 400};
        box.constraints.preferredHeight     = {UiLayoutUnit::Pixels, 180};
        context.ui.setLayout(context.surface, panel, box);
        toolui::setSurfacePayload(context.ui, context.surface, panel, toolui::SurfaceRole::Overlay);
        gts::ui::setWidgetState(context, panel, true, true, true);

        gts::ui::UiLabelWidget title;
        title.build(context,
                    panel,
                    toolLabel(font,
                              spec.title,
                              toolui::rect(0.06f, 0.06f, 0.88f, 0.18f),
                              ToolTheme::text,
                              ToolTheme::headerTextScale));
        gts::ui::UiLabelWidget hint;
        hint.build(context,
                   panel,
                   toolLabel(font,
                             spec.prompt,
                             toolui::rect(0.06f, 0.26f, 0.88f, hasField ? 0.14f : 0.36f),
                             ToolTheme::mutedText,
                             ToolTheme::bodyTextScale));
        if (hasField)
        {
            auto desc =
                toolButton(font, spec.field, toolui::rect(0.06f, 0.43f, 0.88f, 0.19f), ToolTheme::bodyTextScale);
            desc.accessibilityName = desc.text;
            name.build(context, panel, desc);
            name.sync(context, pending.value);
        }
        if (spec.offerSave)
            save.build(context,
                       panel,
                       toolButton(font, "Save", toolui::rect(.06f, .72f, .28f, .18f), ToolTheme::buttonTextScale));
        cancel.build(context,
                     panel,
                     toolButton(font, "Cancel", toolui::rect(0.38f, 0.72f, 0.26f, 0.18f), ToolTheme::buttonTextScale));
        confirm.build(
            context,
            panel,
            toolButton(font, confirmText, toolui::rect(0.66f, 0.72f, 0.28f, 0.18f), ToolTheme::buttonTextScale));
        UiModalDesc dialog;
        dialog.owner           = overlay;
        dialog.initialFocus    = hasField ? name.root() : cancel.root();
        dialog.dismissOnCancel = false;
        modal                  = context.ui.pushModal(context.surface, dialog);
        if (hasField)
            name.beginEditing(context);
    }

    bool ToolCommandDialog::canConfirm() const
    {
        return !name.valid() || pending.value.find_first_not_of(" \t\r\n") != std::string::npos;
    }

    void ToolCommandDialog::sync(gts::ui::UiWidgetContext& context)
    {
        if (modal != UI_INVALID_MODAL)
        {
            if (name.valid())
            {
                name.sync(context, pending.value);
                styleToolField(context, name);
            }
            const bool ready = canConfirm();
            syncToolButton(context, confirm, true, confirmText, ready, false, commandButtonStyle(pending));
            if (save.valid())
                syncToolButton(context, save, true, "Save", true, true, ToolButtonStyle::Change);
            syncToolButton(context, cancel, true, "Cancel", true, false);
        }
    }

    bool ToolCommandDialog::onEvent(gts::ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue& commands)
    {
        if (modal == UI_INVALID_MODAL)
            return false;
        if (event.consumed || event.phase != UiEventPhase::Target)
            return true;
        const bool fieldKey = name.valid() && event.target == name.root() && event.type == UiEventType::KeyDown;
        const auto key      = static_cast<GtsKey>(event.keyCode);
        if (name.valid())
        {
            name.onEvent(context, event);
            if (name.consumeTextChanged())
                pending.value = name.text();
        }
        confirm.onEvent(context, event);
        if (save.valid())
        {
            save.onEvent(context, event);
            if (save.consumePressed())
            {
                pending.boolValue = true;
                commands.push(std::move(pending));
                close(context);
                event.consume();
                return true;
            }
        }
        cancel.onEvent(context, event);
        if (cancel.consumePressed() || event.type == UiEventType::NavigationCancel ||
            (fieldKey && key == GtsKey::Escape) || (event.type == UiEventType::PointerClick && event.target == overlay))
        {
            close(context);
            event.consume();
        }
        else if (confirm.consumePressed() || (fieldKey && key == GtsKey::Enter))
        {
            if (!canConfirm())
            {
                name.beginEditing(context);
                return true;
            }
            commands.push(std::move(pending));
            close(context);
            event.consume();
        }
        return true;
    }

    void ToolCommandDialog::close(gts::ui::UiWidgetContext& context)
    {
        if (modal == UI_INVALID_MODAL)
            return;
        context.ui.popModal(context.surface, modal);
        if (name.valid())
            name.destroy(context);
        confirm.destroy(context);
        if (save.valid())
            save.destroy(context);
        cancel.destroy(context);
        context.ui.removeNode(context.surface, overlay);
        modal   = UI_INVALID_MODAL;
        overlay = UI_INVALID_HANDLE;
    }

} // namespace gts::tools
