#include "UiCheckboxWidget.h"

#include <utility>
#include "UiAccessibilityManager.h"
#include "UiNode.h"
#include "UiSurfaceMetrics.h"
#include "UiSystem.h"

namespace gts::ui
{
    namespace
    {
        constexpr float IndicatorWidth = 34.0f;
    }

    void UiCheckboxWidget::build(UiWidgetContext& context, UiHandle parent, UiButtonDesc desc, bool checked)
    {
        desc.navigationRole          = UiNavigationRole::Checkbox;
        desc.semanticRole            = UiSemanticRole::Checkbox;
        desc.horizontalAlign         = UiHorizontalAlign::Left;
        desc.labelLayout.anchorMin.x = 0;
        UiButtonWidget::build(context, parent, desc);
        auto layout                            = fillLayout();
        layout.constraints.preferredWidth      = {UiLayoutUnit::Pixels, IndicatorWidth};
        layout.constraints.preferredHeight     = {UiLayoutUnit::Pixels, 18.0f};
        layout.constraints.horizontalAlignment = UiLayoutAlignment::Start;
        layout.constraints.verticalAlignment   = UiLayoutAlignment::Center;
        indicator.build(context, rootHandle, layout);
        setChecked(context, checked);
    }

    void UiCheckboxWidget::setChecked(UiWidgetContext& context, bool checked)
    {
        const auto& text   = *context.document.findNode(label());
        auto        layout = text.layout;
        layout.offsetMin.x = IndicatorWidth / context.document.surfaceMetrics().pixelWidth();
        context.ui.setLayout(context.surface, label(), layout);
        const auto tint = context.document.resolveTextData(text, context.ui.theme(context.surface)).color;
        indicator.sync(context, checked ? "common/checked" : "common/unchecked", tint);

        auto*       accessibility = context.ui.accessibilityManager(context.surface);
        const auto* semantic      = accessibility->semanticDesc(rootHandle);
        if (semantic && semantic->checked != checked)
        {
            auto updated    = *semantic;
            updated.checked = checked;
            accessibility->setSemantic(rootHandle, std::move(updated));
        }
    }
} // namespace gts::ui
