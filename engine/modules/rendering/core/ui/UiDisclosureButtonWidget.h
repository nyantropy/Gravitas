#pragma once

#include <array>

#include "UiWidget.h"

namespace gts::ui
{
    class UiDisclosureButtonWidget final : public UiButtonWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiButtonDesc& desc);
        void sync(UiWidgetContext& context, bool expanded, UiHandle popup = UI_INVALID_HANDLE);

        private:
        std::array<UiHandle, 2> chevron{};
    };
} // namespace gts::ui
