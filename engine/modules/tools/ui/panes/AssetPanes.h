#pragma once

#include <array>
#include <string>

#include "ToolPaneBase.h"
#include "ToolStringUtils.h"

namespace gts::tools
{
    class AssetBrowserPane final : public ToolPaneBase
    {
        public:
        AssetBrowserPane();

        void build(gts::ui::UiWidgetContext& context,
                   UiHandle                  parent,
                   BitmapFont*               font,
                   const UiLayoutSpec&       layout) override;

        void update(gts::ui::UiWidgetContext& context,
                    const ToolShellView&      view,
                    const UiLayoutSpec&       layout,
                    bool                      visible) override;

        void onEvent(gts::ui::UiWidgetContext& context,
                     UiEvent&                  event,
                     ToolCommandQueue&         commands,
                     const ToolShellView&      view) override;

        void destroy(gts::ui::UiWidgetContext& context) override;

        private:
        static constexpr size_t MaxRows = 10;

        ToolListSection<MaxRows> assets;
    };

    class AssetPreviewPane final : public ToolPaneBase
    {
        public:
        AssetPreviewPane();

        UiHandle assetPreviewImageHandle() const override;

        void build(gts::ui::UiWidgetContext& context,
                   UiHandle                  parent,
                   BitmapFont*               font,
                   const UiLayoutSpec&       layout) override;

        void update(gts::ui::UiWidgetContext& context,
                    const ToolShellView&      view,
                    const UiLayoutSpec&       layout,
                    bool                      visible) override;

        void onEvent(gts::ui::UiWidgetContext&, UiEvent&, ToolCommandQueue&, const ToolShellView&) override;

        void destroy(gts::ui::UiWidgetContext& context) override;

        private:
        gts::ui::UiPanelWidget headerPanel;
        gts::ui::UiLabelWidget title;
        gts::ui::UiLabelWidget path;
        gts::ui::UiLabelWidget state;
        gts::ui::UiPanelWidget previewPanel;
        gts::ui::UiImageWidget previewImage;
        gts::ui::UiLabelWidget previewTitle;
        gts::ui::UiLabelWidget material;
        gts::ui::UiLabelWidget model;
        gts::ui::UiLabelWidget texture;
        gts::ui::UiLabelWidget bounds;
        gts::ui::UiLabelWidget source;
        gts::ui::UiPanelWidget footerPanel;
        gts::ui::UiLabelWidget footer;
    };

} // namespace gts::tools
