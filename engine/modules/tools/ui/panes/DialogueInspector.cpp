#include "DialogueInspector.h"

#include <utility>

#include "EngineToolUiHelpers.h"
#include "ToolPaneWidgets.h"
#include "ToolTheme.h"
#include "UiEvent.h"
#include "UiSystem.h"

namespace gts::tools
{
    void DialogueInspector::build(ui::UiWidgetContext& context, UiHandle parent, BitmapFont* inFont)
    {
        font  = inFont;
        panel = context.ui.createNode(context.surface, UiNodeType::Rect, parent);
        toolui::setRectPayload(context.ui, context.surface, panel, ToolTheme::paneBackground);
        empty.build(context,
                    panel,
                    toolLabel(font,
                              "Select a node to edit",
                              ui::fillLayout(),
                              ToolTheme::mutedText,
                              ToolTheme::bodyTextScale,
                              UiHorizontalAlign::Center));
        ui::UiScrollViewDesc viewport;
        viewport.layout          = toolui::rect(.04f, 0, .93f, 1);
        viewport.wheelStepPixels = 56;
        viewport.indicatorColor  = ToolTheme::mutedText;
        scroll.build(context, panel, viewport);

        ui::UiStackDesc column;
        column.layout                = toolui::rect(0, 0, .98f, 1);
        column.layout.stackGapPixels = 7;
        stack.build(context, scroll.root(), column);
        const auto row = [](float height)
        {
            auto layout                        = ui::fillLayout();
            layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, height};
            return layout;
        };
        const auto group = [&](float height)
        {
            const auto handle = context.ui.createNode(context.surface, UiNodeType::Container, stack.root());
            ui::setWidgetState(context, handle, true, true, false);
            context.ui.setLayout(context.surface, handle, row(height));
            return handle;
        };

        heading.build(
            context, stack.root(), toolLabel(font, "", row(40), ToolTheme::focus, ToolTheme::headerTextScale));
        const auto left    = toolui::rect(0, 0, .49f, 1);
        const auto right   = toolui::rect(.51f, 0, .49f, 1);
        const auto actions = group(34);
        duplicate.build(context, actions, toolButton(font, "Duplicate", left, ToolTheme::buttonTextScale));
        remove.build(context, actions, toolButton(font, "Delete", right, ToolTheme::buttonTextScale));
        const auto flow = group(34);
        start.build(context, flow, toolButton(font, "Set start", left, ToolTheme::buttonTextScale));
        end.build(context, flow, toolButton(font, "Immediate end", right, ToolTheme::buttonTextScale));

        speakerTitle.build(
            context, stack.root(), toolLabel(font, "Speaker", row(26), ToolTheme::mutedText, ToolTheme::bodyTextScale));
        speaker.build(context, stack.root(), toolButton(font, "Narration", row(36), ToolTheme::bodyTextScale));
        textTitle.build(context,
                        stack.root(),
                        toolLabel(font, "Dialogue", row(26), ToolTheme::mutedText, ToolTheme::bodyTextScale));
        text.build(context,
                   stack.root(),
                   toolButton(font, "Write dialogue...", row(166), ToolTheme::bodyTextScale),
                   ui::UiTextFieldMode::Multiline);
        const auto choices = group(38);
        choicesTitle.build(
            context, choices, toolLabel(font, "Choices", left, ToolTheme::mutedText, ToolTheme::bodyTextScale));
        addChoice.build(context, choices, toolButton(font, "+ Choice", right, ToolTheme::buttonTextScale));
    }

    void DialogueInspector::sync(ui::UiWidgetContext& context, const UiLayoutSpec& layout, const DialogueDraft* draft)
    {
        ui::setWidgetState(context, panel, draft, draft, draft);
        context.ui.setLayout(context.surface, panel, layout);
        empty.setVisible(context, draft && draft->selection.empty());
        scroll.setVisible(context, draft && !draft->selection.empty());
        if (!draft || draft->selection.empty())
        {
            selected.clear();
            return;
        }
        const auto& graph = draft->document.graph;
        const auto& node  = graph.nodes.at(draft->selection);
        const bool  first = node.id == graph.startNode;
        if (selected != node.id)
        {
            selected = node.id;
            scroll.setContentOffset(context, {});
        }
        heading.setText(context, node.id);
        syncToolButton(context, duplicate, true, "Duplicate", true, false);
        syncToolButton(context, remove, true, "Delete", !first, false, ToolButtonStyle::Action, true);
        syncToolButton(context, start, true, first ? "Start node" : "Set start", !first, first);
        syncToolButton(context, end, true, "Immediate end", node.nextNode.empty() && node.choices.empty(), node.end);
        syncToolButton(context, addChoice, true, "+ Choice", !node.end, false);
        speaker.sync(context, node.speaker);
        text.sync(context, node.text);
        styleToolField(context, speaker);
        styleToolField(context, text);
        choicesTitle.setText(context, "Choices   /   " + std::to_string(node.choices.size()));
        while (rows.size() > node.choices.size())
        {
            context.ui.removeNode(context.surface, rows.back().root);
            rows.pop_back();
        }
        while (rows.size() < node.choices.size())
        {
            auto& row = rows.emplace_back();
            row.root  = context.ui.createNode(context.surface, UiNodeType::Container, stack.root());
            ui::setWidgetState(context, row.root, true, true, false);
            auto layout                        = ui::fillLayout();
            layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, 68};
            context.ui.setLayout(context.surface, row.root, layout);
            row.text.build(context,
                           row.root,
                           toolButton(font, "Choice text", toolui::rect(0, 0, 1, .5f), ToolTheme::bodyTextScale));
            row.target.build(context,
                             row.root,
                             toolLabel(font,
                                       "",
                                       toolui::rect(0, .54f, .5f, .45f),
                                       ToolTheme::mutedText,
                                       ToolTheme::smallTextScale,
                                       UiHorizontalAlign::Left,
                                       1));
            row.up.build(context,
                         row.root,
                         toolButton(font, "Up", toolui::rect(.51f, .54f, .13f, .45f), ToolTheme::smallTextScale));
            row.down.build(context,
                           row.root,
                           toolButton(font, "Down", toolui::rect(.65f, .54f, .19f, .45f), ToolTheme::smallTextScale));
            row.remove.build(context,
                             row.root,
                             toolButton(font, "X", toolui::rect(.86f, .54f, .14f, .45f), ToolTheme::smallTextScale));
        }
        if (revealChoice && !rows.empty())
        {
            scroll.reveal(context, rows.back().root);
            revealChoice = false;
        }
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const auto& choice = node.choices[i];
            auto&       row    = rows[i];
            row.text.sync(context, choice.text);
            styleToolField(context, row.text, choice.text.find_first_not_of(" \t\r\n") == std::string::npos);
            row.target.setText(
                context, std::to_string(i + 1) + "   >   " + (choice.targetNode.empty() ? "End" : choice.targetNode));
            syncToolButton(context, row.up, true, "Up", i > 0, false);
            syncToolButton(context, row.down, true, "Down", i + 1 < rows.size(), false);
            syncToolButton(context, row.remove, true, "X", true, false, ToolButtonStyle::Action, true);
        }
    }

    bool
    DialogueInspector::edit(ui::UiWidgetContext& context, UiEvent& event, DialogueDraft& draft, glm::vec2 canvasSize)
    {
        if (!ui::eventTargetsHandle(event, panel) || draft.selection.empty())
            return false;
        scroll.onEvent(context, event);
        if (event.consumed)
            return false;
        auto&      graph = draft.document.graph;
        auto&      node  = graph.nodes.at(draft.selection);
        const auto write = [&](ui::UiTextFieldWidget& field, std::string& value)
        {
            field.onEvent(context, event);
            if (!field.consumeTextChanged() || value == field.text())
                return false;
            draft.editText(value, field.text());
            return true;
        };
        if (write(speaker, node.speaker) || write(text, node.text))
            return true;

        duplicate.onEvent(context, event);
        remove.onEvent(context, event);
        start.onEvent(context, event);
        end.onEvent(context, event);
        addChoice.onEvent(context, event);
        if (duplicate.consumePressed())
            draft.addNode(true, canvasSize);
        else if (remove.consumePressed())
            draft.deleteNode();
        else if (start.consumePressed())
        {
            draft.checkpoint();
            graph.startNode = node.id;
            draft.arrange(true);
        }
        else if (end.consumePressed())
        {
            draft.checkpoint();
            node.end = !node.end;
        }
        else if (addChoice.consumePressed())
        {
            draft.checkpoint();
            node.choices.emplace_back().text = "New choice";
            revealChoice                     = true;
        }
        else
        {
            for (std::size_t i = 0; i < rows.size() && i < node.choices.size(); ++i)
            {
                auto& row = rows[i];
                if (write(row.text, node.choices[i].text))
                    return true;
                row.up.onEvent(context, event);
                row.down.onEvent(context, event);
                row.remove.onEvent(context, event);
                const bool up   = row.up.consumePressed() && i > 0;
                const bool down = row.down.consumePressed() && i + 1 < node.choices.size();
                if (!up && !down && !row.remove.consumePressed())
                    continue;
                draft.checkpoint();
                if (up || down)
                    std::swap(node.choices[i], node.choices[up ? i - 1 : i + 1]);
                else
                    node.choices.erase(node.choices.begin() + i);
                draft.updateLoops();
                return true;
            }
            return false;
        }
        return true;
    }

    void DialogueInspector::destroy(ui::UiWidgetContext& context)
    {
        context.ui.removeNode(context.surface, panel);
        panel = UI_INVALID_HANDLE;
        rows.clear();
    }
} // namespace gts::tools
