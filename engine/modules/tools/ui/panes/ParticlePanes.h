#pragma once

#include <array>
#include <string>

#include "ToolPaneBase.h"
#include "ToolStringUtils.h"

namespace gts::tools
{
    class EffectHierarchyPane final : public ToolPaneBase
    {
        public:
        EffectHierarchyPane();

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
        static constexpr size_t MaxEffectRows  = 6;
        static constexpr size_t MaxEmitterRows = 5;
        static constexpr size_t MaxModuleRows  = 4;

        ToolListSection<MaxEffectRows>  effects;
        ToolListSection<MaxEmitterRows> emitters;
        ToolListSection<MaxModuleRows>  modules;
    };

    class EmitterDetailsPane final : public ToolPaneBase
    {
        public:
        EmitterDetailsPane();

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
        ToolInspectorSection<2> details;
    };

    class ParticlePreviewViewportPane final : public ToolPaneBase
    {
        public:
        ParticlePreviewViewportPane();

        UiHandle previewImageHandle() const override;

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
        gts::ui::UiPanelWidget previewPanel;
        gts::ui::UiImageWidget previewImage;
        gts::ui::UiPanelWidget previewTopBar;
        gts::ui::UiPanelWidget previewBottomBar;
        gts::ui::UiPanelWidget previewStatsChip;
        gts::ui::UiPanelWidget previewPlaybackChip;
        gts::ui::UiLabelWidget previewViewportTitle;
        gts::ui::UiLabelWidget previewViewportContext;
        gts::ui::UiLabelWidget previewStats;
        gts::ui::UiLabelWidget previewEmitter;
        gts::ui::UiLabelWidget previewCamera;
        gts::ui::UiLabelWidget previewPlayback;
        gts::ui::UiLabelWidget placeholder;
        gts::ui::UiPanelWidget statusStrip;
        gts::ui::UiLabelWidget previewStatus;
        gts::ui::UiLabelWidget previewTarget;
        gts::ui::UiPanelWidget actionBar;
        ToolToolbarRow<4>      actions;
    };

} // namespace gts::tools
