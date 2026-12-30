#include "OverlayMenu.h"
#include <algorithm>
#include <utility>
#include "ToolPaneWidgets.h"
#include "UiModalManager.h"
#include "UiSurfaceMetrics.h"
#include "UiSystem.h"

namespace gts::tools
{
    namespace
    {
        constexpr std::array Labels{"Physics colliders",
                                    "Triggers",
                                    "Terrain collision",
                                    "Lights",
                                    "Particle effects",
                                    "Cameras",
                                    "Object bounds"};
        static_assert(Labels.size() == debugdraw::OverlayCount);
    } // namespace

    void OverlayMenu::build(gts::ui::UiWidgetContext& context, UiHandle parent, gts::ui::UiButtonDesc desc)
    {
        desc.labelLayout.anchorMin.x = 0.09f;
        trigger.build(context, parent, desc);
    }

    void OverlayMenu::update(gts::ui::UiWidgetContext& context, bool visible, debugdraw::WorldOverlays values)
    {
        if (!visible)
            close(context);
        const bool open = modal != UI_INVALID_MODAL;
        syncToolButton(context, trigger, visible, "Overlays", true, open);
        trigger.sync(context, open, panel);
        if (!open)
            return;
        const auto  anchor  = context.document.findNode(trigger.root())->computedLayout.bounds;
        const auto& metrics = context.document.surfaceMetrics();
        const float width   = std::min(1.0f, 224.0f / metrics.pixelWidth());
        const float top     = anchor.y + anchor.height + 6.f / metrics.pixelHeight();
        const float height  = std::min(1.f - top, (rows.size() * 36.f + 12.f) / metrics.pixelHeight());
        context.ui.setLayout(
            context.surface, panel, toolui::rect(std::max(0.f, anchor.x + anchor.width - width), top, width, height));
        for (size_t i = 0; i < rows.size(); ++i)
        {
            syncToolButton(context, rows[i], true, Labels[i], true, false, ToolButtonStyle::Row);
            rows[i].setChecked(context, values[i]);
        }
    }

    bool OverlayMenu::onEvent(gts::ui::UiWidgetContext& context,
                              UiEvent&                  event,
                              ToolCommandQueue&         commands,
                              BitmapFont*               font)
    {
        if (modal == UI_INVALID_MODAL)
        {
            trigger.onEvent(context, event);
            if (!trigger.consumePressed())
                return false;
            overlay = context.ui.createNode(context.surface, UiNodeType::Container, context.compositionRoot);
            context.ui.setLayout(context.surface, overlay, gts::ui::fillLayout());
            gts::ui::setWidgetState(context, overlay, true, true, true);
            panel = context.ui.createNode(context.surface, UiNodeType::Rect, overlay);
            toolui::setSurfacePayload(context.ui, context.surface, panel, toolui::SurfaceRole::Overlay);
            gts::ui::setWidgetState(context, panel, true, true, true);
            const float units = rows.size() * 36.f + 12.f;
            for (size_t i = 0; i < rows.size(); ++i)
            {
                const auto layout = toolui::rect(.025f, (6.f + i * 36.f) / units, .95f, 34.f / units);
                rows[i].build(context,
                              panel,
                              toolButton(font, Labels[i], layout, ToolTheme::bodyTextScale, UiHorizontalAlign::Left),
                              false);
            }
            UiModalDesc desc;
            desc.owner           = overlay;
            desc.initialFocus    = rows.front().root();
            desc.dismissOnCancel = false;
            modal                = context.ui.pushModal(context.surface, desc);
            return true;
        }
        if (event.consumed || event.phase != UiEventPhase::Target)
            return true;
        if (event.type == UiEventType::NavigationCancel ||
            (event.type == UiEventType::PointerClick && event.target == overlay))
        {
            close(context);
            event.consume();
            return true;
        }
        for (size_t i = 0; i < rows.size(); ++i)
        {
            rows[i].onEvent(context, event);
            if (!rows[i].consumePressed())
                continue;
            ToolCommand command(ToolCommandType::ToggleOverlay);
            command.index = i;
            commands.push(std::move(command));
            event.consume();
            break;
        }
        return true;
    }

    void OverlayMenu::close(gts::ui::UiWidgetContext& context)
    {
        if (modal == UI_INVALID_MODAL)
            return;
        context.ui.popModal(context.surface, modal);
        for (auto& row : rows)
            row.destroy(context);
        context.ui.removeNode(context.surface, overlay);
        modal   = UI_INVALID_MODAL;
        overlay = panel = UI_INVALID_HANDLE;
    }

    void OverlayMenu::destroy(gts::ui::UiWidgetContext& context)
    {
        close(context);
        trigger.destroy(context);
    }
} // namespace gts::tools
