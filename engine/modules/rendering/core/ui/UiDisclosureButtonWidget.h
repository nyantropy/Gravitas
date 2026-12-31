#pragma once

#include "UiIconWidget.h"
#include "UiWidget.h"

namespace gts::ui
{
    enum class UiDisclosureStyle
    {
        Heading,
        Tree,
        BottomPane
    };

    class UiDisclosureButtonWidget final : public UiButtonWidget
    {
        public:
        void build(UiWidgetContext&    context,
                   UiHandle            parent,
                   const UiButtonDesc& desc,
                   UiDisclosureStyle   style = UiDisclosureStyle::Heading);
        void sync(UiWidgetContext& context, bool expanded, UiHandle popup = UI_INVALID_HANDLE);

        private:
        UiIconWidget      chevron;
        UiDisclosureStyle style = UiDisclosureStyle::Heading;
    };
} // namespace gts::ui
