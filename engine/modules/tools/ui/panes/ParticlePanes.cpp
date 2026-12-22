#include "ParticlePanes.h"
#include <utility>
#include <string>
#include "ToolPaneBase.h"

namespace gts::tools
{
    EffectHierarchyPane::EffectHierarchyPane()
        : ToolPaneBase({ToolPaneId::EffectHierarchy, ToolDockArea::Left, "Effect Hierarchy", false, true, 0})
    {
    }

    void EffectHierarchyPane::build(gts::ui::UiWidgetContext& context,
                                    UiHandle                  parent,
                                    BitmapFont*               font,
                                    const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::paneBackground, true);

        ToolListSectionDesc section;
        section.showCount       = true;
        section.headerHeight    = {UiLayoutUnit::Pixels, 42.0f};
        section.rowHeight       = {UiLayoutUnit::Pixels, 30.0f};
        section.wheelStepPixels = section.rowHeight.value + DefaultEditorTheme.spacing.rowGapPixels;

        section.title       = "Effects";
        section.stackLayout = toolui::rect(0.05f, 0.0f, 0.92f, 0.40f);
        effects.build(context, content(), font, section);

        section.title       = "Emitters";
        section.stackLayout = toolui::rect(0.05f, 0.40f, 0.92f, 0.20f);
        emitters.build(context, content(), font, section);

        section.title       = "Modules";
        section.stackLayout = toolui::rect(0.05f, 0.60f, 0.92f, 0.40f);
        modules.build(context, content(), font, section);
    }

    void EffectHierarchyPane::update(gts::ui::UiWidgetContext& context,
                                     const ToolShellView&      view,
                                     const UiLayoutSpec&       layout,
                                     bool                      visible)
    {
        updateRoot(context, layout, visible);
        if (!visible)
            return;

        effects.sync(context, visible, view.effects);
        emitters.sync(context, visible, view.emitters);
        modules.sync(context, visible, view.modules);
    }

    void EffectHierarchyPane::onEvent(gts::ui::UiWidgetContext& context,
                                      UiEvent&                  event,
                                      ToolCommandQueue&         commands,
                                      const ToolShellView&      view)
    {
        effects.onEvent(context, event);
        emitters.onEvent(context, event);
        modules.onEvent(context, event);

        size_t rowIndex = 0;
        if (effects.consumeRowPressed(rowIndex) && rowIndex < view.effects.size() && !view.effects[rowIndex].selected)
        {
            ToolCommand command;
            command.type  = ToolCommandType::OpenParticleEffect;
            command.value = view.effects[rowIndex].id;
            commands.push(std::move(command));
        }

        if (emitters.consumeRowPressed(rowIndex) && rowIndex < view.emitters.size())
        {
            ToolCommand command;
            command.type  = ToolCommandType::SelectEmitter;
            command.index = rowIndex;
            commands.push(command);
        }

        if (modules.consumeRowPressed(rowIndex) && rowIndex < view.modules.size())
        {
            ToolCommand command;
            command.type  = ToolCommandType::SelectModule;
            command.index = rowIndex;
            commands.push(command);
        }
    }

    void EffectHierarchyPane::destroy(gts::ui::UiWidgetContext& context)
    {
        effects.destroy(context);
        emitters.destroy(context);
        modules.destroy(context);
        destroyRoot(context);
    }

    ParticlePreviewViewportPane::ParticlePreviewViewportPane()
        : ToolPaneBase({ToolPaneId::ParticlePreviewViewport, ToolDockArea::Center, "Particle Preview", false, true, 0})
    {
    }

    UiHandle ParticlePreviewViewportPane::previewImageHandle() const
    {
        return previewImage.root();
    }

    void ParticlePreviewViewportPane::build(gts::ui::UiWidgetContext& context,
                                            UiHandle                  parent,
                                            BitmapFont*               font,
                                            const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::viewportBackground, false);
        previewImage.build(context, content(), image(gts::ui::fillLayout()));
        placeholder.build(
            context,
            content(),
            label(
                "", gts::ui::fillLayout(), ToolTheme::mutedText, ToolTheme::bodyTextScale, UiHorizontalAlign::Center));
    }

    void ParticlePreviewViewportPane::update(gts::ui::UiWidgetContext& context,
                                             const ToolShellView&      view,
                                             const UiLayoutSpec&       layout,
                                             bool                      visible)
    {
        updateRoot(context, layout, visible);
        if (!visible)
            return;

        const bool ready = view.particleLoaded && view.previewTexture != 0;
        previewImage.setVisible(context, ready);
        placeholder.setVisible(context, !ready);
        if (ready)
        {
            UiImageData imageData;
            imageData.textureID = view.previewTexture;
            context.ui.setPayload(context.surface, previewImage.root(), imageData);
        }
        else
            placeholder.setText(context, view.particleLoaded ? "Preparing preview" : "Choose an effect to preview");
    }

    void
    ParticlePreviewViewportPane::onEvent(gts::ui::UiWidgetContext&, UiEvent&, ToolCommandQueue&, const ToolShellView&)
    {
    }

    void ParticlePreviewViewportPane::destroy(gts::ui::UiWidgetContext& context)
    {
        placeholder.destroy(context);
        previewImage.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
