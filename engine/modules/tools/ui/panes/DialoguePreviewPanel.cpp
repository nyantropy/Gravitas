#include "DialoguePreviewPanel.h"

#include "EngineToolUiHelpers.h"
#include "ToolPaneWidgets.h"
#include "ToolTheme.h"
#include "UiEvent.h"
#include "UiSystem.h"

namespace gts::tools
{
    namespace
    {
        UiLayoutSpec previewRow(float pixels)
        {
            auto layout                        = ui::fillLayout();
            layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, pixels};
            return layout;
        }
    } // namespace

    DialoguePreviewPanel::DialoguePreviewPanel(DialoguePreview& inPreview)
        : preview(inPreview), setup(inPreview.setupCatalog)
    {
    }

    void DialoguePreviewPanel::build(ui::UiWidgetContext& context, UiHandle parent, BitmapFont* inFont)
    {
        font              = inFont;
        const auto column = [&](ui::UiScrollViewWidget& scroll, ui::UiStackWidget& stack)
        {
            const auto panel = context.ui.createNode(context.surface, UiNodeType::Rect, parent);
            toolui::setRectPayload(context.ui, context.surface, panel, ToolTheme::paneBackground);
            ui::UiScrollViewDesc viewport;
            viewport.layout          = toolui::rect(.05f, .015f, .93f, .97f);
            viewport.wheelStepPixels = 56;
            viewport.indicatorColor  = ToolTheme::mutedText;
            scroll.build(context, panel, viewport);
            ui::UiStackDesc list;
            list.layout                = toolui::rect(0, 0, .96f, 1);
            list.layout.stackGapPixels = 12;
            stack.build(context, scroll.root(), list);
            return panel;
        };
        valuesPanel                              = column(valuesScroll, values);
        storyPanel                               = column(storyScroll, story);
        auto wrapped                             = ui::fillLayout();
        wrapped.constraints.preferredHeight.unit = UiLayoutUnit::Content;
        const auto header                        = ToolTheme::headerTextScale;
        const auto text                          = ToolTheme::bodyTextScale;
        stateTitle.build(
            context, values.root(), toolLabel(font, "Preview state", previewRow(30), ToolTheme::success, header));
        initial.build(context, values.root(), toolButton(font, "Initial values", previewRow(36), text));
        state.build(
            context, values.root(), toolLabel(font, "", wrapped, ToolTheme::text, text, UiHorizontalAlign::Left, 0));
        actionsTitle.build(
            context, values.root(), toolLabel(font, "Last step", previewRow(28), ToolTheme::focus, header));
        actions.build(context,
                      values.root(),
                      toolLabel(font, "", wrapped, ToolTheme::mutedText, text, UiHorizontalAlign::Left, 0));
        current.build(context,
                      story.root(),
                      toolLabel(font, "", wrapped, ToolTheme::mutedText, text, UiHorizontalAlign::Left, 0));
        speaker.build(
            context, story.root(), toolLabel(font, "", wrapped, ToolTheme::focus, header, UiHorizontalAlign::Left, 0));
        body.build(
            context, story.root(), toolLabel(font, "", wrapped, ToolTheme::text, header, UiHorizontalAlign::Left, 0));
    }

    void DialoguePreviewPanel::sync(ui::UiWidgetContext& context,
                                    const UiLayoutSpec&  left,
                                    const UiLayoutSpec&  right,
                                    const DialogueDraft* draft)
    {
        const bool visible = draft && preview.active();
        for (auto handle : {valuesPanel, storyPanel})
            ui::setWidgetState(context, handle, visible, visible, visible);
        if (!visible)
        {
            setup.close(context);
            return;
        }
        context.ui.setLayout(context.surface, valuesPanel, left);
        context.ui.setLayout(context.surface, storyPanel, right);
        syncToolButton(context,
                       initial,
                       true,
                       "Initial values",
                       !preview.setupCatalog.actions.empty() && !setup.active(),
                       setup.active());
        state.setText(context, preview.story.empty() ? "No values" : preview.story);
        actions.setText(context, preview.actions.empty() ? "No actions" : preview.actions);
        storyScroll.setVisible(context, !setup.active());
        if (setup.active())
        {
            setup.syncSetup(context, preview.setup);
            return;
        }
        const auto& node = draft->document.graph.nodes.at(preview.current);
        current.setText(context, "Preview   /   " + node.id);
        if (!preview.handoff.empty())
        {
            speaker.setText(context, preview.handoff);
            body.setText(context, "Simulated interaction. Return to " + preview.returnGraph + ".");
        }
        else if (preview.options.empty())
        {
            speaker.setText(context, "Dialogue ended");
            body.setText(context, "Restart to try another route.");
        }
        else
        {
            speaker.setText(context, node.speaker.empty() ? "Narration" : node.speaker);
            body.setText(context, node.text);
        }
        while (choices.size() > preview.options.size())
        {
            choices.back().destroy(context);
            choices.pop_back();
        }
        while (choices.size() < preview.options.size())
            choices.emplace_back().build(
                context, story.root(), toolButton(font, "", previewRow(52), ToolTheme::bodyTextScale));
        for (std::size_t i = 0; i < choices.size(); ++i)
            syncToolButton(context, choices[i], true, preview.options[i], true, false);
    }

    bool DialoguePreviewPanel::edit(ui::UiWidgetContext& context, UiEvent& event, const DialogueDraft& draft)
    {
        valuesScroll.onEvent(context, event);
        if (setup.active())
        {
            if (!setup.editSetup(context, event, preview.setup))
                return false;
            restart(context, draft);
            return true;
        }
        else
        {
            initial.onEvent(context, event);
            if (initial.consumePressed())
            {
                setup.open(context, storyPanel, font, DialogueRules::Group::Setup);
                return false;
            }
            storyScroll.onEvent(context, event);
            if (event.consumed)
                return false;
            for (std::size_t i = 0; i < choices.size() && i < preview.options.size(); ++i)
            {
                choices[i].onEvent(context, event);
                if (choices[i].consumePressed())
                {
                    preview.advance(draft.document.graph, i);
                    storyScroll.setContentOffset(context, {});
                    return true;
                }
            }
            return false;
        }
    }

    void DialoguePreviewPanel::restart(ui::UiWidgetContext& context, const DialogueDraft& draft)
    {
        preview.restart(draft.document.graph, draft.selection);
        setup.close(context);
        valuesScroll.setContentOffset(context, {});
        storyScroll.setContentOffset(context, {});
    }

    void DialoguePreviewPanel::destroy(ui::UiWidgetContext& context)
    {
        setup.close(context);
        context.ui.removeNode(context.surface, valuesPanel);
        context.ui.removeNode(context.surface, storyPanel);
        choices.clear();
    }
} // namespace gts::tools
