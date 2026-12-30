#pragma once

#include <string>
#include <string_view>

#include "UiWidget.h"

namespace gts::ui
{
    class UiIconWidget final : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiLayoutSpec& layout);
        void sync(UiWidgetContext& context, std::string_view icon, UiColor tint);

        private:
        std::string     name;
        texture_id_type texture = 0;
    };
} // namespace gts::ui
