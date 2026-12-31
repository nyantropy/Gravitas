#include "PreviewPane.h"

namespace gts::tools
{
    PreviewPane::PreviewPane() : ToolPaneBase({ToolPaneId::Preview, ToolDockArea::Center, "Preview", false, true, true})
    {
    }

    void
    PreviewPane::build(gts::ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font, const UiLayoutSpec& layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::viewportBackground, false);
        previewImage.build(context, content(), image(gts::ui::fillLayout()));
        placeholder.build(context,
                          content(),
                          label("",
                                toolui::rect(0.06f, 0, 0.88f, 1),
                                ToolTheme::mutedText,
                                ToolTheme::bodyTextScale,
                                UiHorizontalAlign::Center,
                                0));
    }

    void PreviewPane::update(gts::ui::UiWidgetContext& context,
                             const ToolShellView&      view,
                             const UiLayoutSpec&       layout,
                             bool                      visible)
    {
        updateRoot(context, layout, visible);
        if (!visible)
            return;

        const bool ready = (!view.texturePreview.empty() || view.previewTexture != 0) && view.previewMessage.empty();
        previewImage.setVisible(context, ready);
        placeholder.setVisible(context, !ready);
        if (ready)
        {
            UiImageData imageData;
            if (view.textureSelected)
            {
                imageData.imageAsset = view.texturePreview;
                imageData.colorSpace = view.texturePreviewSpace;
                imageData.fitInside  = true;
            }
            else
                imageData.textureID = view.previewTexture;
            context.ui.setPayload(context.surface, previewImage.root(), imageData);
        }
        else
        {
            placeholder.setText(context, view.previewMessage.empty() ? "Preparing preview" : view.previewMessage);
            toolui::setTextColor(context.ui,
                                 context.surface,
                                 placeholder.root(),
                                 view.activeWorkspace == ToolWorkspace::Assets && !view.assets.empty() &&
                                         !view.previewMessage.empty()
                                     ? ToolTheme::warning
                                     : ToolTheme::mutedText);
        }
    }

    void PreviewPane::onEvent(gts::ui::UiWidgetContext&, UiEvent&, ToolCommandQueue&, const ToolShellView&) {}

    void PreviewPane::destroy(gts::ui::UiWidgetContext& context)
    {
        placeholder.destroy(context);
        previewImage.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
