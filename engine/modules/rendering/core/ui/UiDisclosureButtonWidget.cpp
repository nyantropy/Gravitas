#include "UiDisclosureButtonWidget.h"

#include <utility>

#include "UiAccessibilityManager.h"
#include "UiNode.h"
#include "UiSystem.h"

namespace gts::ui
{
    void UiDisclosureButtonWidget::build(UiWidgetContext& context, UiHandle parent, const UiButtonDesc& desc)
    {
        UiButtonWidget::build(context, parent, desc);
        auto layout                            = fillLayout();
        layout.constraints.preferredWidth      = {UiLayoutUnit::Pixels, 34.0f};
        layout.constraints.preferredHeight     = {UiLayoutUnit::Pixels, 28.0f};
        layout.constraints.horizontalAlignment = UiLayoutAlignment::End;
        layout.constraints.verticalAlignment   = UiLayoutAlignment::Center;
        for (auto& line : chevron)
        {
            line = context.ui.createNode(context.surface, UiNodeType::Line, rootHandle);
            context.ui.setLayout(context.surface, line, layout);
            setWidgetState(context, line, true, false, false);
        }
    }

    void UiDisclosureButtonWidget::sync(UiWidgetContext& context, bool expanded, UiHandle popup)
    {
        UiLineData edge;
        edge.color =
            context.document.resolveTextData(*context.document.findNode(label()), context.ui.theme(context.surface))
                .color;
        edge.thickness = context.document.findNode(chevron.front())->computedLayout.bounds.height * 0.06f;
        edge.end       = {0.50f, expanded ? 0.39f : 0.61f};
        for (size_t i = 0; i < chevron.size(); ++i)
        {
            edge.start = {i == 0 ? 0.35f : 0.65f, expanded ? 0.59f : 0.41f};
            context.ui.setPayload(context.surface, chevron[i], edge);
        }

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
