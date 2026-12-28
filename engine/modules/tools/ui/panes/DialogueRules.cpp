#include "DialogueRules.h"

#include <algorithm>
#include <cstdint>
#include <utility>

#include "DialogueOperations.h"
#include "EngineToolUiHelpers.h"
#include "ToolPaneWidgets.h"
#include "ToolTheme.h"
#include "UiEvent.h"
#include "UiSystem.h"

namespace gts::tools
{
    namespace
    {
        UiLayoutSpec rowLayout(float height)
        {
            auto layout                        = ui::fillLayout();
            layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, height};
            return layout;
        }
    } // namespace

    DialogueRules::Row::Row(ui::UiWidgetContext&     context,
                            UiHandle                 parent,
                            BitmapFont*              font,
                            const std::string&       inId,
                            const DialogueOperation* spec)
        : id(inId)
    {
        root = context.ui.createNode(context.surface, UiNodeType::Rect, parent);
        ui::setWidgetState(context, root, true, true, false);
        toolui::setRectPayload(context.ui, context.surface, root, ToolTheme::cardBackground);
        const float height = 88 + (spec ? spec->arguments.size() * 42.f : 0);
        context.ui.setLayout(context.surface, root, rowLayout(height));
        const auto rect = [height](float x, float y, float w, float h)
        {
            return toolui::rect(x, y / height, w, h / height);
        };
        const auto scale = ToolTheme::smallTextScale;
        title.build(
            context,
            root,
            toolLabel(
                font, spec ? spec->label : id, rect(.03f, 0, .53f, 44), ToolTheme::text, ToolTheme::bodyTextScale));
        up.build(context, root, toolButton(font, "Up", rect(.57f, 6, .12f, 31), scale));
        down.build(context, root, toolButton(font, "Down", rect(.70f, 6, .17f, 31), scale));
        remove.build(context, root, toolButton(font, "X", rect(.88f, 6, .1f, 31), scale));
        description.build(context,
                          root,
                          toolLabel(font,
                                    spec ? spec->description : "Unknown operation. Arguments preserved.",
                                    rect(.03f, 43, .94f, 38),
                                    spec ? ToolTheme::mutedText : ToolTheme::warning,
                                    scale));
        if (!spec)
            return;
        for (const auto& argument : spec->arguments)
        {
            const float y     = 84 + 42.f * fields.size();
            auto&       field = fields.emplace_back();
            field.label.build(
                context, root, toolLabel(font, argument.label, rect(.03f, y, .26f, 34), ToolTheme::text, scale));
            const auto layout = rect(.30f, y, .67f, 34);
            if (argument.kind == DialogueArgumentKind::Text || argument.kind == DialogueArgumentKind::Integer)
                field.text.build(context,
                                 root,
                                 toolButton(font,
                                            argument.kind == DialogueArgumentKind::Integer ? "Integer" : argument.label,
                                            layout,
                                            ToolTheme::bodyTextScale));
            else
            {
                auto desc                  = toolDropdown(font, argument.label, layout);
                desc.button.text           = "Select...";
                desc.button.fontSizePixels = scale;
                field.dropdown.build(context, root, desc);
            }
        }
    }

    DialogueRules::DialogueRules(const DialogueToolCatalog& inCatalog) : catalog(inCatalog) {}

    bool DialogueRules::active() const
    {
        return scroll.root() != UI_INVALID_HANDLE;
    }

    void DialogueRules::open(
        ui::UiWidgetContext& context, UiHandle parent, BitmapFont* inFont, Group inGroup, std::size_t index)
    {
        font   = inFont;
        group  = inGroup;
        choice = index;
        ui::UiScrollViewDesc viewport;
        viewport.layout          = toolui::rect(.04f, 0, .93f, 1);
        viewport.wheelStepPixels = 56;
        viewport.indicatorColor  = ToolTheme::mutedText;
        scroll.build(context, parent, viewport);
        ui::UiStackDesc column;
        column.layout                = toolui::rect(0, 0, .98f, 1);
        column.layout.stackGapPixels = 8;
        stack.build(context, scroll.root(), column);
        back.build(
            context, stack.root(), toolButton(font, "< Back to node", rowLayout(34), ToolTheme::buttonTextScale));
        heading.build(
            context, stack.root(), toolLabel(font, "", rowLayout(46), ToolTheme::focus, ToolTheme::headerTextScale));
        hint.build(
            context, stack.root(), toolLabel(font, "", rowLayout(44), ToolTheme::mutedText, ToolTheme::bodyTextScale));
        auto picker        = toolDropdown(font, "Add operation", rowLayout(36));
        picker.button.text = group == Group::Conditions ? "+ Add condition" : "+ Add action";
        add.build(context, stack.root(), picker);
    }

    void DialogueRules::sync(ui::UiWidgetContext&           context,
                             const dialogue::DialogueGraph& graph,
                             const dialogue::DialogueNode&  node)
    {
        const bool onChoice = group == Group::Conditions || group == Group::Actions;
        if (onChoice && choice >= node.choices.size())
        {
            close(context);
            return;
        }
        const auto* branch  = onChoice ? &node.choices[choice] : nullptr;
        const auto* handoff = branch ? dialogueHandoff(catalog, *branch) : nullptr;
        syncToolButton(context, back, true, "< Back to node", true, false);
        heading.setText(context, branch ? std::to_string(choice + 1) + "   /   " + branch->text : node.id);
        std::string help;
        switch (group)
        {
        case Group::Entry:
            help = "On entry   /   Run in order";
            break;
        case Group::Exit:
            help = "On exit   /   Run in order";
            break;
        case Group::Conditions:
            help = "Show this choice when all conditions pass.";
            break;
        case Group::Actions:
            if (handoff)
                help = "Return to " +
                       (handoff->returnGraphId == graph.id ? graph.startNode : handoff->returnGraphId + " (start)");
            else if (!branch->targetNode.empty())
                help = "Then go to " + branch->targetNode + ". Disconnect to add a handoff.";
            else
                help = "Run in order, then end dialogue.";
            break;
        case Group::Setup:
            return;
        }
        hint.setText(context, help);
        if (group == Group::Conditions)
            syncList(context, branch->conditions, false);
        else
            syncList(context,
                     branch                  ? branch->actions
                     : group == Group::Entry ? node.onEnterActions
                                             : node.onExitActions,
                     branch && branch->targetNode.empty() && !handoff);
    }

    void DialogueRules::syncSetup(ui::UiWidgetContext& context, const std::vector<dialogue::DialogueAction>& actions)
    {
        syncToolButton(context, back, true, "Apply and restart", true, false);
        heading.setText(context, "Initial story values");
        hint.setText(context, "Run before each preview. These changes stay in this preview.");
        syncList(context, actions, false);
    }

    template <class Item>
    void DialogueRules::syncList(ui::UiWidgetContext& context, const std::vector<Item>& items, bool allowHandoff)
    {
        const auto& operations = group == Group::Conditions ? catalog.conditions : catalog.actions;
        std::vector<ui::UiDropdownOption> options;
        for (std::size_t i = 0; i < operations.size(); ++i)
        {
            const auto& operation = operations[i];
            if (!operation.returnGraphId.empty() && !allowHandoff)
                continue;
            options.push_back({static_cast<uint32_t>(i + 1), operation.label});
        }
        if (operations.empty())
            hint.setText(context, "No definitions supplied by the host.");
        add.sync(context, options, 0);

        if (!std::ranges::equal(rows,
                                items,
                                [](const auto& row, const auto& item)
                                {
                                    return row.id == item.id;
                                }))
            clearRows(context);
        for (std::size_t i = 0; i < items.size(); ++i)
        {
            const auto& item = items[i];
            const auto* spec = findOperation(operations, item.id);
            if (rows.size() == i)
                rows.emplace_back(context, stack.root(), font, item.id, spec);
            auto& row = rows[i];
            syncToolButton(context, row.up, true, "Up", i > 0, false);
            syncToolButton(context, row.down, true, "Down", i + 1 < items.size(), false);
            syncToolButton(context, row.remove, true, "X", true, false, ToolButtonStyle::Action, true);
            for (std::size_t j = 0; j < row.fields.size(); ++j)
            {
                auto&             field    = row.fields[j];
                const auto&       argument = spec->arguments[j];
                const auto        found    = item.args.find(argument.key);
                const bool        missing  = found == item.args.end();
                const std::string value    = missing ? "" : found->second;
                if (field.text.root() != UI_INVALID_HANDLE)
                {
                    field.text.sync(context, value);
                    styleToolField(
                        context, field.text, !(missing && argument.optional) && !validArgument(argument, value));
                    continue;
                }
                const auto&                       values = argumentOptions(argument);
                std::vector<ui::UiDropdownOption> choices;
                if (argument.optional)
                    choices.push_back({0, "Default"});
                uint32_t selected = 0;
                for (std::size_t k = 0; k < values.size(); ++k)
                {
                    choices.push_back({static_cast<uint32_t>(k + 1), values[k]});
                    if (values[k] == value && !missing)
                        selected = choices.back().value;
                }
                if (!missing && selected == 0)
                {
                    selected = static_cast<uint32_t>(values.size() + 1);
                    choices.push_back({selected, "? " + value});
                }
                field.dropdown.sync(context, choices, selected);
            }
        }
        if (reveal && !rows.empty())
            scroll.reveal(context, rows.back().root);
        reveal = false;
    }

    bool DialogueRules::edit(ui::UiWidgetContext& context, UiEvent& event, DialogueDraft& draft)
    {
        auto& node = draft.document.graph.nodes.at(draft.selection);
        if (group == Group::Entry || group == Group::Exit)
            return editList(context, event, group == Group::Entry ? node.onEnterActions : node.onExitActions, &draft);
        if (choice >= node.choices.size())
            return false;
        auto& branch = node.choices[choice];
        if (group == Group::Actions)
            return editList(context, event, branch.actions, &draft);
        if (!editList(context, event, branch.conditions, &draft))
            return false;
        draft.updateLoops();
        return true;
    }

    bool DialogueRules::editSetup(ui::UiWidgetContext&                   context,
                                  UiEvent&                               event,
                                  std::vector<dialogue::DialogueAction>& actions)
    {
        editList(context, event, actions, nullptr);
        return back.consumePressed();
    }

    template <class Item>
    bool DialogueRules::editList(ui::UiWidgetContext& context,
                                 UiEvent&             event,
                                 std::vector<Item>&   items,
                                 DialogueDraft*       draft)
    {
        scroll.onEvent(context, event);
        if (event.consumed)
            return false;
        back.onEvent(context, event);
        if (group != Group::Setup && back.consumePressed())
        {
            close(context);
            return false;
        }
        const auto& operations = group == Group::Conditions ? catalog.conditions : catalog.actions;
        add.onEvent(context, event);
        if (const auto index = add.consumeSelection())
        {
            const auto& spec = operations.at(*index - 1);
            if (draft)
                draft->checkpoint();
            auto& item = items.emplace_back();
            item.id    = spec.id;
            for (const auto& argument : spec.arguments)
            {
                if (argument.optional)
                    continue;
                const auto& options = argumentOptions(argument);
                if ((argument.kind == DialogueArgumentKind::Boolean ||
                     argument.kind == DialogueArgumentKind::Selection) &&
                    !options.empty())
                    item.args[argument.key] = options.front();
                else
                    item.args[argument.key] = argument.kind == DialogueArgumentKind::Integer ? "0" : "";
            }
            reveal = true;
            return true;
        }
        for (std::size_t i = 0; i < rows.size() && i < items.size(); ++i)
        {
            auto& row  = rows[i];
            auto& item = items[i];
            if (row.id != item.id)
                continue;
            row.up.onEvent(context, event);
            row.down.onEvent(context, event);
            row.remove.onEvent(context, event);
            const bool up   = row.up.consumePressed() && i > 0;
            const bool down = row.down.consumePressed() && i + 1 < items.size();
            if (up || down || row.remove.consumePressed())
            {
                if (draft)
                    draft->checkpoint();
                if (up || down)
                    std::swap(item, items[up ? i - 1 : i + 1]);
                else
                    items.erase(items.begin() + i);
                return true;
            }
            const auto* spec = findOperation(operations, item.id);
            for (std::size_t j = 0; j < row.fields.size(); ++j)
            {
                auto&       field    = row.fields[j];
                const auto& argument = spec->arguments[j];
                if (field.text.root() != UI_INVALID_HANDLE)
                {
                    field.text.onEvent(context, event);
                    if (!field.text.consumeTextChanged())
                        continue;
                    const auto found = item.args.find(argument.key);
                    if (found != item.args.end())
                    {
                        if (draft)
                            draft->editText(found->second, field.text.text());
                        else
                            found->second = field.text.text();
                        if (argument.optional && field.text.text().empty())
                            item.args.erase(found);
                    }
                    else
                    {
                        if (draft)
                            draft->checkpoint();
                        item.args.emplace(argument.key, field.text.text());
                    }
                    return true;
                }
                field.dropdown.onEvent(context, event);
                if (const auto selected = field.dropdown.consumeSelection())
                {
                    if (draft)
                        draft->checkpoint();
                    if (*selected == 0)
                        item.args.erase(argument.key);
                    else
                        item.args[argument.key] = argumentOptions(argument).at(*selected - 1);
                    return true;
                }
            }
        }
        return false;
    }

    void DialogueRules::clearRows(ui::UiWidgetContext& context)
    {
        for (auto& row : rows)
        {
            for (auto& field : row.fields)
                if (field.dropdown.root() != UI_INVALID_HANDLE)
                    field.dropdown.destroy(context);
            context.ui.removeNode(context.surface, row.root);
        }
        rows.clear();
    }

    void DialogueRules::close(ui::UiWidgetContext& context)
    {
        if (!active())
            return;
        clearRows(context);
        add.destroy(context);
        scroll.destroy(context);
        reveal = false;
    }
} // namespace gts::tools
