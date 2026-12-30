#include "UiDisclosureButtonWidget.h"

#include <utility>

#include "UiAccessibilityManager.h"
#include "UiNode.h"
#include "UiSystem.h"

namespace gts::ui
{
    void UiDisclosureButtonWidget::build(UiWidgetContext&    context,
                                         UiHandle            parent,
                                         const UiButtonDesc& desc,
                                         UiDisclosureStyle   indicator)
    {
        UiButtonWidget::build(context, parent, desc);
        style                              = indicator;
        auto layout                        = fillLayout();
        layout.constraints.preferredWidth  = {UiLayoutUnit::Pixels, style == UiDisclosureStyle::Tree ? 16.0f : 34.0f};
        layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, 16.0f};
        layout.constraints.horizontalAlignment =
            style == UiDisclosureStyle::Tree ? UiLayoutAlignment::Center : UiLayoutAlignment::End;
        layout.constraints.verticalAlignment = UiLayoutAlignment::Center;
        chevron.build(context, rootHandle, layout);
    }

    void UiDisclosureButtonWidget::sync(UiWidgetContext& context, bool expanded, UiHandle popup)
    {
        const auto color =
            context.document.resolveTextData(*context.document.findNode(label()), context.ui.theme(context.surface))
                .color;
        const bool tree = style == UiDisclosureStyle::Tree;
        const auto icon = tree ? (expanded ? "common/down" : "common/right") : (expanded ? "common/up" : "common/down");
        chevron.sync(context, icon, color);

        auto*       accessibility = context.ui.accessibilityManager(context.surface);
        const auto* semantic      = accessibility->semanticDesc(rootHandle);
        if (semantic && (semantic->expanded != expanded || semantic->relationships.popup != popup))
        {
            auto updated                = *semantic;
            updated.expanded            = expanded;
            updated.relationships.popup = popup;
            accessibility->setSemantic(rootHandle, std::move(updated));
        }
    }
} // namespace gts::ui
