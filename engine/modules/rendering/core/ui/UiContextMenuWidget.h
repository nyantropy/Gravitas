#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "UiInteraction.h"
#include "UiNode.h"
#include "UiWidget.h"

namespace gts::ui
{
    struct UiContextMenuItem
    {
        uint32_t               id;
        std::string            label;
        bool                   enabled         = true;
        bool                   separatorBefore = false;
        std::string            icon{};
        std::optional<UiColor> textColor{};
    };

    struct UiContextMenuStyle
    {
        UiRectData    panel;
        UiButtonStyle row;
        BitmapFont*   font;
        float         fontSizePixels;
    };

    class UiContextMenuWidget final : public UiWidget
    {
        public:
        void                    open(UiWidgetContext&                   context,
                                     UiVec2                             position,
                                     const std::string&                 title,
                                     std::span<const UiContextMenuItem> items,
                                     const UiContextMenuStyle&          style);
        void                    sync(UiWidgetContext& context);
        void                    onEvent(UiWidgetContext& context, UiEvent& event) override;
        std::optional<uint32_t> consumeAction();
        void                    destroy(UiWidgetContext& context) override;

        private:
        struct Row
        {
            UiContextMenuItem item;
            UiButtonWidget    button;
        };

        std::vector<Row>        rows;
        UiButtonStyle           palette;
        UiScrollViewWidget      scroll;
        UiModalId               modal = UI_INVALID_MODAL;
        std::optional<uint32_t> action;
    };
} // namespace gts::ui
