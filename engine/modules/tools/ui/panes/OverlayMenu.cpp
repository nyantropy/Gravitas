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
        struct Option
        {
            debugdraw::WorldOverlay overlay;
            const char*             label;
        };

        constexpr std::array Options{Option{debugdraw::PhysicsColliders, "Physics colliders"},
                                     Option{debugdraw::Triggers, "Triggers"},
                                     Option{debugdraw::TerrainCollision, "Terrain collision"},
                                     Option{debugdraw::Lights, "Lights"},
                                     Option{debugdraw::ParticleEffects, "Particle effects"},
                                     Option{debugdraw::Cameras, "Cameras"},
                                     Option{debugdraw::ObjectBounds, "Object bounds"}};
        static_assert(Options.size() == debugdraw::OverlayCount);

        constexpr float RowHeight   = 36.f;
        constexpr float Padding     = 6.f;
        constexpr float PanelHeight = Options.size() * RowHeight + 2.f * Padding;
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
        const float top     = anchor.y + anchor.height + Padding / metrics.pixelHeight();
        const float height  = std::min(1.f - top, PanelHeight / metrics.pixelHeight());
        context.ui.setLayout(
            context.surface, panel, toolui::rect(std::max(0.f, anchor.x + anchor.width - width), top, width, height));
        for (size_t i = 0; i < rows.size(); ++i)
        {
            syncToolButton(context, rows[i], true, Options[i].label, true, false, ToolButtonStyle::MenuItem);
            rows[i].setChecked(context, values[Options[i].overlay]);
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
            for (size_t i = 0; i < rows.size(); ++i)
            {
                const auto layout =
                    toolui::rect(.025f, (Padding + i * RowHeight) / PanelHeight, .95f, (RowHeight - 2.f) / PanelHeight);
                rows[i].build(
                    context,
                    panel,
                    toolButton(font, Options[i].label, layout, ToolTheme::bodyTextScale, UiHorizontalAlign::Left),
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
            command.index = Options[i].overlay;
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
