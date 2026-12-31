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
        style                             = indicator;
        auto layout                       = fillLayout();
        layout.constraints.preferredWidth = {UiLayoutUnit::Pixels, style == UiDisclosureStyle::Heading ? 34.0f : 16.0f};
        layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, 16.0f};
        layout.constraints.horizontalAlignment =
            style == UiDisclosureStyle::Heading ? UiLayoutAlignment::End : UiLayoutAlignment::Center;
        layout.constraints.verticalAlignment = UiLayoutAlignment::Center;
        chevron.build(context, rootHandle, layout);
    }

    void UiDisclosureButtonWidget::sync(UiWidgetContext& context, bool expanded, UiHandle popup)
    {
        const auto color =
            context.document.resolveTextData(*context.document.findNode(label()), context.ui.theme(context.surface))
                .color;
        const char* icon = expanded ? "common/up" : "common/down";
        if (style == UiDisclosureStyle::Tree)
            icon = expanded ? "common/down" : "common/right";
        else if (style == UiDisclosureStyle::BottomPane)
            icon = expanded ? "common/down" : "common/up";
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
