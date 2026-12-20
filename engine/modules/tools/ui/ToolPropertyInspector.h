#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "EngineToolUiHelpers.h"
#include "ToolPaneWidgets.h"
#include "ToolPropertyTypes.h"
#include "ToolStringUtils.h"
#include "ToolTheme.h"
#include "UiWidget.h"

namespace gts::tools
{
    class ToolPropertyRow
    {
        public:
        void build(gts::ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font, const UiLayoutSpec& layout);

        void sync(gts::ui::UiWidgetContext& context, bool rowVisible, const ToolPropertyDescriptor& descriptor);

        void onEvent(gts::ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue& commands);

        void destroy(gts::ui::UiWidgetContext& context);

        private:
        static UiLayoutSpec nameLayout();

        static UiLayoutSpec valueLayout(bool hasControls);

        static std::string valueText(const ToolPropertyDescriptor& descriptor);

        ToolCommand baseCommand() const;

        void emitStepped(ToolCommandQueue& commands, int direction) const;

        bool                   visible = false;
        ToolPropertyDescriptor property;
        gts::ui::UiPanelWidget rowPanel;
        gts::ui::UiPanelWidget rail;
        gts::ui::UiLabelWidget name;
        gts::ui::UiLabelWidget value;
        ToolToolbarRow<1>      toggle;
        ToolToolbarRow<2>      stepper;
    };

    template <size_t MaxSections, size_t MaxRowsPerSection> class ToolPropertyInspector
    {
        public:
        void build(gts::ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font, const UiLayoutSpec& layout)
        {
            gts::ui::UiStackDesc stackDesc;
            stackDesc.layout = layout;
            stackDesc.axis   = UiLayoutAxis::Vertical;
            stackDesc.gap    = DefaultEditorTheme.spacing.widgetGap;
            stack.build(context, parent, stackDesc);

            for (size_t sectionIndex = 0; sectionIndex < MaxSections; ++sectionIndex)
            {
                gts::ui::UiPanelDesc headerDesc;
                headerDesc.layout = toolStackItem(ToolTheme::panelHeaderHeight);
                headerDesc.styleClass.clear();
                headerDesc.enabled      = true;
                headerDesc.interactable = false;
                sectionHeaderPanels[sectionIndex].build(context, stack.root(), headerDesc);
                toolui::setSurfacePayload(context.ui,
                                          context.surface,
                                          sectionHeaderPanels[sectionIndex].root(),
                                          toolui::SurfaceRole::SectionHeader);
                sectionHeaders[sectionIndex].build(context,
                                                   sectionHeaderPanels[sectionIndex].content(),
                                                   toolLabel(font,
                                                             "",
                                                             toolui::rect(0.030f, 0.080f, 0.940f, 0.840f),
                                                             ToolTheme::text,
                                                             ToolTheme::headerTextScale));
                for (ToolPropertyRow& row : rows[sectionIndex])
                    row.build(context, stack.root(), font, toolStackItem(ToolTheme::propertyRowHeight));
            }
        }

        void sync(gts::ui::UiWidgetContext& context, bool visible, const std::vector<ToolPropertySection>& sections)
        {
            stack.setVisible(context, visible);

            for (size_t sectionIndex = 0; sectionIndex < MaxSections; ++sectionIndex)
            {
                const bool sectionVisible =
                    visible && sectionIndex < sections.size() && !sections[sectionIndex].properties.empty();
                sectionHeaders[sectionIndex].setVisible(context, sectionVisible);
                sectionHeaderPanels[sectionIndex].setVisible(context, sectionVisible);
                if (sectionVisible)
                    sectionHeaders[sectionIndex].setText(context, sections[sectionIndex].title);

                for (size_t rowIndex = 0; rowIndex < MaxRowsPerSection; ++rowIndex)
                {
                    ToolPropertyDescriptor descriptor;
                    const bool rowVisible = sectionVisible && rowIndex < sections[sectionIndex].properties.size();
                    if (rowVisible)
                        descriptor = sections[sectionIndex].properties[rowIndex];
                    rows[sectionIndex][rowIndex].sync(context, rowVisible, descriptor);
                }
            }
        }

        void onEvent(gts::ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue& commands)
        {
            for (auto& sectionRows : rows)
            {
                for (ToolPropertyRow& row : sectionRows)
                    row.onEvent(context, event, commands);
            }
        }

        void destroy(gts::ui::UiWidgetContext& context)
        {
            for (gts::ui::UiLabelWidget& header : sectionHeaders)
                header.destroy(context);
            for (gts::ui::UiPanelWidget& panel : sectionHeaderPanels)
                panel.destroy(context);
            for (auto& sectionRows : rows)
            {
                for (ToolPropertyRow& row : sectionRows)
                    row.destroy(context);
            }
            stack.destroy(context);
        }

        private:
        gts::ui::UiStackWidget                                                  stack;
        std::array<gts::ui::UiPanelWidget, MaxSections>                         sectionHeaderPanels;
        std::array<gts::ui::UiLabelWidget, MaxSections>                         sectionHeaders;
        std::array<std::array<ToolPropertyRow, MaxRowsPerSection>, MaxSections> rows;
        std::vector<ToolPropertySection>                                        sections;
    };
} // namespace gts::tools
