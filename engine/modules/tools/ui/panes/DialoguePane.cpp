#include "DialoguePane.h"

#include <algorithm>
#include <filesystem>
#include <vector>

#include "ToolStringUtils.h"
#include "UiSurfaceMetrics.h"

namespace gts::tools
{
    DialoguePane::DialoguePane(DialogueEditorSession& session)
        : ToolPaneBase({.id                 = ToolPaneId::Dialogue,
                        .dockArea           = ToolDockArea::Center,
                        .title              = "Dialogue",
                        .visibleInWorld     = false,
                        .visibleInParticles = false,
                        .visibleInAssets    = false,
                        .visibleInDialogue  = true}),
          editor(session), canvas(session)
    {
    }

    void
    DialoguePane::build(ui::UiWidgetContext& context, UiHandle parent, BitmapFont* inFont, const UiLayoutSpec& layout)
    {
        buildRoot(context, parent, inFont, layout, ToolTheme::barBackground, true);
        rail = context.ui.createNode(context.surface, UiNodeType::Rect, content());
        toolui::setRectPayload(context.ui, context.surface, rail, ToolTheme::paneBackground);
        ui::setWidgetState(context, rail, true, true, true);
        ToolListSectionDesc list;
        list.title       = "Conversations";
        list.stackLayout = toolui::rect(.05f, 0, .9f, .30f);
        files.build(context, rail, font, list);
        list.title        = "Nodes";
        list.stackLayout  = toolui::rect(.05f, .30f, .9f, .70f);
        list.rowTextScale = ToolTheme::smallTextScale;
        outline.build(context, rail, font, list);

        const auto fill = ui::fillLayout();
        title.build(context, content(), label("", fill, ToolTheme::text, ToolTheme::headerTextScale));
        hint.build(context, content(), label("", fill, ToolTheme::mutedText, ToolTheme::smallTextScale));
        start.build(context, content(), button("Start", fill, ToolTheme::buttonTextScale));
        fit.build(context, content(), button("Fit graph", fill, ToolTheme::buttonTextScale));
        arrange.build(context, content(), button("Arrange", fill, ToolTheme::buttonTextScale));
        canvas.build(context, content(), font);
        message.build(context,
                      content(),
                      label("",
                            toolui::rect(.32f, .25f, .6f, .5f),
                            ToolTheme::warning,
                            ToolTheme::bodyTextScale,
                            UiHorizontalAlign::Center,
                            0));
    }

    void DialoguePane::update(ui::UiWidgetContext& context,
                              const ToolShellView& view,
                              const UiLayoutSpec&  layout,
                              bool                 visible)
    {
        updateRoot(context, layout, visible);
        if (!visible)
        {
            canvas.cancel();
            return;
        }
        const auto& metrics = context.document.surfaceMetrics();
        const float width   = metrics.pixelWidth();
        const float height  = std::max(1.0f, (1 - view.topBarHeight) * metrics.pixelHeight());
        const float left    = std::min(276.0f, width * .26f);
        const float tools   = std::min(304.0f, (width - left) * .57f);
        const auto  place   = [&](UiHandle handle, float x, float y, float w, float h)
        {
            context.ui.setLayout(context.surface, handle, toolui::rect(x / width, y / height, w / width, h / height));
        };
        place(rail, 0, 0, left, height);
        place(title.root(), left + 16, 0, std::max(1.0f, width - left - tools - 32), 50);
        place(hint.root(), left + 16, height - 36, width - left - 28, 36);
        place(start.root(), width - tools, 8, tools * .30f - 6, 34);
        place(fit.root(), width - tools * .70f, 8, tools * .35f - 6, 34);
        place(arrange.root(), width - tools * .35f, 8, tools * .35f - 10, 34);
        const auto extent = glm::max(glm::vec2(1), glm::vec2(width - left, height - 86));
        canvas.sync(context, toolui::rect(left / width, 50 / height, extent.x / width, extent.y / height), extent);

        const auto* draft   = editor.current();
        const bool  changed = displayedFile != editor.selected;
        if (changed || displayedFiles != editor.files)
        {
            displayedFile  = editor.selected;
            displayedFiles = editor.files;
            std::vector<ToolSelectableRowData> rows;
            for (const auto& file : displayedFiles)
                rows.push_back(
                    {file, std::filesystem::path(file).replace_extension().generic_string(), file == editor.selected});
            files.sync(context, rows);
        }
        if (changed || (draft && displayedNode != draft->selection))
        {
            std::vector<ToolSelectableRowData> rows;
            displayedNode.clear();
            if (draft)
            {
                displayedNode = draft->selection;
                for (const auto& id : draft->order)
                    rows.push_back({id, id, id == displayedNode});
            }
            outline.sync(context, rows);
        }
        message.setVisible(context, !editor.error.empty());
        message.setText(context, editor.error);
        syncToolButton(context, start, true, "Start", draft, false);
        syncToolButton(context, fit, true, "Fit graph", draft, false);
        syncToolButton(context, arrange, true, "Arrange", draft, false);
        title.setText(context,
                      draft ? draft->document.graph.id + "    /    " + toolui::fixed(draft->zoom * 100, 0) + "%" +
                                  (draft->dirty ? "    * Draft" : "")
                            : "Dialogue");
        hint.setText(
            context,
            canvas.linking()
                ? "Drop on a node to link   /   Drop on empty space to disconnect   /   Esc to cancel"
                : "Drag to pan   /   Wheel to zoom   /   Drag a right port to link   /   Changes stay in memory");
    }

    void DialoguePane::onEvent(ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue&, const ToolShellView&)
    {
        if (event.target == canvas.root())
        {
            canvas.onEvent(context, event);
            return;
        }
        files.onEvent(context, event);
        std::size_t index = 0;
        if (files.consumeRowPressed(index) && index < editor.files.size())
        {
            canvas.cancel();
            editor.open(editor.files[index]);
            return;
        }
        auto* draft = editor.current();
        if (!draft)
            return;
        outline.onEvent(context, event);
        start.onEvent(context, event);
        fit.onEvent(context, event);
        arrange.onEvent(context, event);
        const auto&     bounds  = context.document.findNode(canvas.root())->computedLayout.bounds;
        const auto&     metrics = context.document.surfaceMetrics();
        const glm::vec2 size{bounds.width * metrics.pixelWidth(), bounds.height * metrics.pixelHeight()};
        if (outline.consumeRowPressed(index) && index < draft->order.size())
            draft->focus(draft->order[index], size);
        else if (start.consumePressed())
            draft->focus(draft->document.graph.startNode, size);
        else if (fit.consumePressed())
            draft->fit(size);
        else if (arrange.consumePressed())
        {
            draft->arrange(false);
            displayedFile.clear();
            draft->fit(size);
            draft->dirty = true;
        }
        else
            return;
        canvas.cancel();
    }

    void DialoguePane::destroy(ui::UiWidgetContext& context)
    {
        files.destroy(context);
        outline.destroy(context);
        title.destroy(context);
        hint.destroy(context);
        message.destroy(context);
        start.destroy(context);
        fit.destroy(context);
        arrange.destroy(context);
        canvas.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
