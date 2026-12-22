#pragma once

#include "UiWidget.h"

namespace gts::ui
{
    class UiColorSwatchWidget final : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiLayoutSpec& layout);
        void sync(UiWidgetContext& context, UiColor color);

        private:
        UiHandle opaque = UI_INVALID_HANDLE;
        UiHandle tinted = UI_INVALID_HANDLE;
    };
} // namespace gts::ui
