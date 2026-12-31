#include "DialogueInspector.h"

#include <utility>

#include "DialogueOperations.h"
#include "EngineToolUiHelpers.h"
#include "ToolPaneWidgets.h"
#include "ToolTheme.h"
#include "UiEvent.h"
#include "UiSystem.h"

namespace gts::tools
{
    DialogueInspector::DialogueInspector(const DialogueToolCatalog& inCatalog) : catalog(inCatalog), rules(inCatalog) {}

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
        presentation.build(
            context, stack.root(), toolButton(font, "Presentation", row(34), ToolTheme::buttonTextScale));
        const auto left    = toolui::rect(0, 0, .49f, 1);
        const auto right   = toolui::rect(.51f, 0, .49f, 1);
        const auto actions = group(34);
        duplicate.build(context, actions, toolButton(font, "Duplicate", left, ToolTheme::buttonTextScale));
        remove.build(context, actions, toolButton(font, "Delete", right, ToolTheme::buttonTextScale));
        const auto flow = group(34);
        start.build(context, flow, toolButton(font, "Set start", left, ToolTheme::buttonTextScale));
        end.build(context, flow, toolButton(font, "Immediate end", right, ToolTheme::buttonTextScale));

        const auto callbacks = group(34);
        entry.build(context, callbacks, toolButton(font, "On entry", left, ToolTheme::buttonTextScale));
        exit.build(context, callbacks, toolButton(font, "On exit", right, ToolTheme::buttonTextScale));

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
        if (!draft || draft->selection.empty())
        {
            rules.close(context);
            staging.close(context);
            scroll.setVisible(context, false);
            selected.clear();
            return;
        }
        const auto& graph = draft->document.graph;
        const auto& node  = graph.nodes.at(draft->selection);
        const bool  first = node.id == graph.startNode;
        if (selected != node.id || graphId != graph.id)
        {
            rules.close(context);
            staging.close(context);
            graphId  = graph.id;
            selected = node.id;
            scroll.setContentOffset(context, {});
        }
        if (rules.active())
            rules.sync(context, graph, node);
        if (staging.active())
            staging.sync(context, *draft);
        scroll.setVisible(context, !rules.active() && !staging.active());
        if (rules.active() || staging.active())
            return;
        heading.setText(context, node.id);
        const auto mode = draft->presentation.cue(node.id).mode.value_or(draft->presentation.mode);
        const auto name = mode == vn::DialogueMode::World     ? "World"
                          : mode == vn::DialogueMode::Ambient ? "Ambient"
                                                              : "Visual novel";
        syncToolButton(context, presentation, true, std::string("Presentation   /   ") + name, true, false);
        syncToolButton(
            context, entry, true, "On entry (" + std::to_string(node.onEnterActions.size()) + ")", true, false);
        syncToolButton(context, exit, true, "On exit (" + std::to_string(node.onExitActions.size()) + ")", true, false);
        syncToolButton(context, duplicate, true, "Duplicate", true, false, ToolButtonStyle::Add);
        syncToolButton(
            context, remove, true, "Delete", !first && graph.nodes.size() > 1, false, ToolButtonStyle::Delete);
        syncToolButton(
            context, start, true, first ? "Start node" : "Set start", !first, first, ToolButtonStyle::Change);
        syncToolButton(context,
                       end,
                       true,
                       "Immediate end",
                       node.nextNode.empty() && node.choices.empty(),
                       node.end,
                       ToolButtonStyle::Change);
        syncToolButton(context,
                       addChoice,
                       true,
                       "+ Choice",
                       !node.end && mode != vn::DialogueMode::Ambient,
                       false,
                       ToolButtonStyle::Add);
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
            layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, 106};
            context.ui.setLayout(context.surface, row.root, layout);
            row.text.build(context,
                           row.root,
                           toolButton(font, "Choice text", toolui::rect(0, 0, 1, .32f), ToolTheme::bodyTextScale));
            row.target.build(context,
                             row.root,
                             toolLabel(font,
                                       "",
                                       toolui::rect(0, .35f, .5f, .29f),
                                       ToolTheme::mutedText,
                                       ToolTheme::smallTextScale,
                                       UiHorizontalAlign::Left,
                                       1));
            row.conditions.build(
                context,
                row.root,
                toolButton(font, "Conditions", toolui::rect(0, .68f, .49f, .30f), ToolTheme::smallTextScale));
            row.actions.build(
                context,
                row.root,
                toolButton(font, "Actions", toolui::rect(.51f, .68f, .49f, .30f), ToolTheme::smallTextScale));
            row.up.build(context,
                         row.root,
                         toolButton(font, "Up", toolui::rect(.51f, .35f, .13f, .29f), ToolTheme::smallTextScale));
            row.down.build(context,
                           row.root,
                           toolButton(font, "Down", toolui::rect(.65f, .35f, .19f, .29f), ToolTheme::smallTextScale));
            row.remove.build(context,
                             row.root,
                             toolButton(font, "X", toolui::rect(.86f, .35f, .14f, .29f), ToolTheme::smallTextScale));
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
            std::string target = choice.targetNode.empty() ? "End" : choice.targetNode;
            if (const auto* handoff = dialogueHandoff(catalog.operations, choice))
                target = handoff->returnGraphId == graph.id ? "Return to start" : "Return to " + handoff->returnGraphId;
            row.target.setText(context, std::to_string(i + 1) + "   >   " + target);
            syncToolButton(context,
                           row.conditions,
                           true,
                           "Conditions (" + std::to_string(choice.conditions.size()) + ")",
                           true,
                           !choice.conditions.empty());
            syncToolButton(context,
                           row.actions,
                           true,
                           "Actions (" + std::to_string(choice.actions.size()) + ")",
                           true,
                           !choice.actions.empty());
            syncToolButton(context, row.up, true, "Up", i > 0, false, ToolButtonStyle::Change);
            syncToolButton(context, row.down, true, "Down", i + 1 < rows.size(), false, ToolButtonStyle::Change);
            syncToolButton(context, row.remove, true, "X", true, false, ToolButtonStyle::Delete);
        }
    }

    bool
    DialogueInspector::edit(ui::UiWidgetContext& context, UiEvent& event, DialogueDraft& draft, glm::vec2 canvasSize)
    {
        if (draft.selection.empty() || selected != draft.selection)
            return false;
        if (rules.active())
            return rules.edit(context, event, draft);
        if (staging.active())
            return staging.edit(context, event, draft);
        if (!ui::eventTargetsHandle(event, panel))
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

        presentation.onEvent(context, event);
        if (presentation.consumePressed())
        {
            staging.open(context, panel, font, catalog);
            return false;
        }
        entry.onEvent(context, event);
        exit.onEvent(context, event);
        if (entry.consumePressed())
            rules.open(context, panel, font, DialogueRules::Group::Entry);
        else if (exit.consumePressed())
            rules.open(context, panel, font, DialogueRules::Group::Exit);
        if (rules.active())
            return false;

        duplicate.onEvent(context, event);
        remove.onEvent(context, event);
        start.onEvent(context, event);
        end.onEvent(context, event);
        addChoice.onEvent(context, event);
        if (duplicate.consumePressed())
            draft.insertCards(draft.copy(), canvasSize);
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
                row.conditions.onEvent(context, event);
                row.actions.onEvent(context, event);
                if (row.conditions.consumePressed())
                    rules.open(context, panel, font, DialogueRules::Group::Conditions, i);
                else if (row.actions.consumePressed())
                    rules.open(context, panel, font, DialogueRules::Group::Actions, i);
                if (rules.active())
                    return false;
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
                return true;
            }
            return false;
        }
        return true;
    }

    void DialogueInspector::destroy(ui::UiWidgetContext& context)
    {
        rules.close(context);
        staging.close(context);
        context.ui.removeNode(context.surface, panel);
        panel = UI_INVALID_HANDLE;
        rows.clear();
    }
} // namespace gts::tools
