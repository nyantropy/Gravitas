#pragma once

#include "UiIconWidget.h"
#include "UiWidget.h"

namespace gts::ui
{
    class UiCheckboxWidget final : public UiButtonWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, UiButtonDesc desc, bool checked);
        void setChecked(UiWidgetContext& context, bool checked);

        private:
        UiIconWidget indicator;
    };
} // namespace gts::ui
