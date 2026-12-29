#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

#include "ToolAnimationControls.h"
#include "ToolPropertyTypes.h"
#include "UiColorSwatchWidget.h"
#include "UiDisclosureButtonWidget.h"
#include "UiDropdownWidget.h"
#include "UiWidget.h"
#include "UiNumberFieldWidget.h"
#include "UiSliderWidget.h"

namespace gts::tools
{
    class ToolPropertyRow
    {
        public:
        void build(gts::ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font, float labelWidth);

        // Float rows return the displayed value, including any slider draft.
        float sync(gts::ui::UiWidgetContext& context, BitmapFont* font, const ToolPropertyDescriptor& descriptor);

        void onEvent(gts::ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue& commands,
                     ToolCommandDialog& dialog, BitmapFont* font);

        void hideAnimationControls(gts::ui::UiWidgetContext& context);
        void destroy(gts::ui::UiWidgetContext& context);

        private:
        static std::string valueText(const ToolPropertyDescriptor& descriptor);

        ToolCommand baseCommand() const;

        void destroyEditors(gts::ui::UiWidgetContext& context);
        void emitStepped(ToolCommandQueue& commands, int direction) const;
        void commitFloat(ToolCommandQueue& commands, float value) const;
        void commitUnsigned(ToolCommandQueue& commands, uint32_t value) const;

        float                                  fieldStart = 0;
        ToolPropertyDescriptor                 property;
        gts::ui::UiPanelWidget                 rowPanel;
        gts::ui::UiLabelWidget                 name;
        gts::ui::UiLabelWidget                 value;
        gts::ui::UiNumberFieldWidget           number;
        gts::ui::UiSliderWidget                slider;
        std::unique_ptr<ToolAnimationControls> animation;
        gts::ui::UiButtonWidget                toggle;
        gts::ui::UiDropdownWidget              dropdown;
        gts::ui::UiButtonWidget                decrement;
        gts::ui::UiButtonWidget                increment;
    };

    class ToolPropertyInspector
    {
        public:
        void build(gts::ui::UiWidgetContext& context, UiHandle parent, const UiLayoutSpec& layout);
        void sync(gts::ui::UiWidgetContext&               context,
                  BitmapFont*                             font,
                  const std::vector<ToolPropertySection>& sections,
                  bool                                    visible = true);
        void onEvent(gts::ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue& commands);
        void destroy(gts::ui::UiWidgetContext& context);

        private:
        struct Section
        {
            std::string                       title;
            std::string                       collapseKey;
            gts::ui::UiStackWidget            stack;
            gts::ui::UiStackWidget            body;
            gts::ui::UiDisclosureButtonWidget toggle;
            gts::ui::UiLabelWidget            header;
            gts::ui::UiColorSwatchWidget      swatch;
            std::vector<ToolPropertyRow>      rows;
        };

        ToolCommandDialog dialog;
        BitmapFont* dialogFont = nullptr;
        gts::ui::UiScrollViewWidget     scroll;
        gts::ui::UiStackWidget          content;
        std::vector<Section>            sections;
        std::unordered_set<std::string> collapsed;
    };
} // namespace gts::tools
