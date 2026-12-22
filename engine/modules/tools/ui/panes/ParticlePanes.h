#pragma once

#include "ToolPaneBase.h"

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
        ToolListSection effects;
        ToolListSection emitters;
        ToolListSection modules;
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
        gts::ui::UiImageWidget previewImage;
        gts::ui::UiLabelWidget placeholder;
    };

} // namespace gts::tools
