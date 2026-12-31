#include "DialoguePane.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <utility>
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
          editor(session), inspector(session.catalog), canvas(session)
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
        list.title                                 = "Nodes";
        list.stackLayout                           = toolui::rect(.05f, .39f, .9f, .61f);
        auto searchLayout                          = toolui::rect(.05f, .30f, .9f, .09f);
        searchLayout.constraints.preferredHeight   = {UiLayoutUnit::Pixels, 34};
        searchLayout.constraints.verticalAlignment = UiLayoutAlignment::Center;
        search.build(context, rail, button("Find in conversation", searchLayout, ToolTheme::smallTextScale));
        list.rowTextScale = ToolTheme::smallTextScale;
        outline.build(context, rail, font, list);

        const auto fill = ui::fillLayout();
        title.build(context, content(), label("", fill, ToolTheme::text, ToolTheme::headerTextScale));
        hint.build(context, content(), label("", fill, ToolTheme::mutedText, ToolTheme::smallTextScale));
        start.build(context, content(), button("Start", fill, ToolTheme::buttonTextScale));
        fit.build(context, content(), button("Fit", fill, ToolTheme::buttonTextScale));
        arrange.build(context, content(), button("Arrange", fill, ToolTheme::buttonTextScale));
        add.build(context, content(), button("+ Node", fill, ToolTheme::buttonTextScale));
        undo.build(context, content(), button("Undo", fill, ToolTheme::buttonTextScale));
        redo.build(context, content(), button("Redo", fill, ToolTheme::buttonTextScale));
        reload.build(context, content(), button("Reload", fill, ToolTheme::buttonTextScale));
        save.build(context, content(), button("Save", fill, ToolTheme::buttonTextScale));
        inspect.build(context, content(), button("Edit", fill, ToolTheme::buttonTextScale));
        issue.build(context, content(), button("", fill, ToolTheme::smallTextScale));
        nextIssue.build(context, content(), button("Next issue", fill, ToolTheme::smallTextScale));
        for (auto* control : {&newGraph, &rename, &selectCards, &copy, &paste, &apply, &cancel})
            control->build(context, content(), button("", fill, ToolTheme::buttonTextScale));
        fileName.build(context, content(), button("File path (folder/name)", fill, ToolTheme::smallTextScale));
        identifier.build(context, content(), button("ID", fill, ToolTheme::smallTextScale));
        inspector.build(context, content(), font);
        canvas.build(context, content(), font);
        message.build(context,
                      content(),
                      label("", fill, ToolTheme::warning, ToolTheme::bodyTextScale, UiHorizontalAlign::Center, 0));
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
        const float left    = std::min(276.0f, width * .23f);
        auto*       draft   = editor.current();
        if (draft && !context.ui.hasTextInputFocus())
            draft->finishTyping();
        const float      right = inspecting && draft && !draft->marked ? std::clamp(width * .24f, 284.f, 386.f) : 0;
        const float      tools = std::min(736.f, width - left);
        const std::array controls{&start, &fit, &arrange, &add, &undo, &redo, &reload, &save, &inspect};
        const float      slot  = tools / controls.size();
        const auto       place = [&](UiHandle handle, float x, float y, float w, float h)
        {
            context.ui.setLayout(context.surface, handle, toolui::rect(x / width, y / height, w / width, h / height));
        };
        place(rail, 0, 0, left, height);
        const bool compact = width - left - tools < 210;
        place(title.root(),
              left + 12,
              compact ? height - 36 : 0,
              compact ? width - left - 20 : width - left - tools - 24,
              compact ? 36 : 50);
        place(hint.root(), left + 12, height - 36, width - left - 20, 36);
        float x = width - tools;
        for (auto* control : controls)
        {
            place(control->root(), x, 8, slot - 5, 34);
            x += slot;
        }
        const bool  editing   = form != Form::None;
        const bool  creating  = form == Form::NewGraph;
        const bool  selecting = draft && draft->marked;
        const auto  count     = selecting ? draft->marked->size() : (draft && !draft->selection.empty() ? 1u : 0u);
        const float span      = std::min(720.f, width - left - 12);
        const float part      = span / 6;
        x                     = left + 6;
        for (auto* control : {&newGraph, &rename, &selectCards, &copy, &paste})
        {
            const float w = control == &newGraph ? 2 * part : part;
            place(control->root(), x, 49, w - 5, 32);
            x += w;
        }
        syncToolButton(context, newGraph, !editing, "+ Conversation", true, false, ToolButtonStyle::Add);
        syncToolButton(context, rename, !editing, "Rename ID", count && !selecting, false, ToolButtonStyle::Change);
        syncToolButton(context, selectCards, !editing, selecting ? "Done" : "Select cards", draft, selecting);
        syncToolButton(
            context, copy, !editing, "Copy (" + std::to_string(count) + ")", count, false, ToolButtonStyle::Inspect);
        syncToolButton(
            context, paste, !editing, "Paste", draft && !editor.clipboard.cards.empty(), false, ToolButtonStyle::Add);
        const float pathWidth = creating ? 2 * part : 0;
        place(fileName.root(), left + 6, 49, 2 * part - 5, 32);
        place(identifier.root(), left + 6 + pathWidth, 49, 4 * part - pathWidth - 5, 32);
        place(apply.root(), left + 6 + 4 * part, 49, part - 5, 32);
        place(cancel.root(), left + 6 + 5 * part, 49, part - 5, 32);
        ui::setWidgetState(context, fileName.root(), creating, creating, creating);
        ui::setWidgetState(context, identifier.root(), editing, editing, editing);
        if (creating)
        {
            fileName.sync(context, inputPath);
            styleToolField(context, fileName);
        }
        if (editing)
        {
            identifier.sync(context, inputId);
            styleToolField(context, identifier);
        }
        syncToolButton(context,
                       apply,
                       editing,
                       creating ? "Create" : "Rename",
                       true,
                       false,
                       creating ? ToolButtonStyle::Add : ToolButtonStyle::Change);
        syncToolButton(context, cancel, editing, "Cancel", true, false);
        const auto extent = glm::max(glm::vec2(1), glm::vec2(width - left - right, height - 124));
        const bool valid  = draft && draft->validate(editor.catalog);
        canvas.sync(context, toolui::rect(left / width, 88 / height, extent.x / width, extent.y / height), extent);
        inspector.sync(context,
                       toolui::rect(1 - right / width, 88 / height, right / width, extent.y / height),
                       inspecting && !selecting ? draft : nullptr);

        search.sync(context, query);
        styleToolField(context, search);
        const bool dirty   = draft && draft->dirty();
        const bool changed = displayedFile != editor.selected;
        if (changed || displayedFiles != editor.files || displayedDirty != dirty)
        {
            displayedDirty = dirty;
            displayedFile  = editor.selected;
            displayedFiles = editor.files;
            std::vector<ToolSelectableRowData> rows;
            for (const auto& file : displayedFiles)
                rows.push_back({file,
                                std::filesystem::path(file).replace_extension().generic_string() +
                                    (editor.dirty(file) ? " *" : ""),
                                file == editor.selected});
            files.sync(context, rows);
        }
        if (changed || refreshOutline || (draft && displayedNode != draft->selection))
        {
            std::vector<ToolSelectableRowData> rows;
            results.clear();
            refreshOutline = false;
            displayedNode.clear();
            if (draft)
            {
                displayedNode = draft->selection;
                for (const auto& id : draft->order)
                {
                    const auto& node = draft->document.graph.nodes.at(id);
                    if (!toolui::matchesSearch(id, query) && !toolui::matchesSearch(node.speaker, query) &&
                        !toolui::matchesSearch(node.text, query) &&
                        std::ranges::none_of(node.choices,
                                             [&](const auto& choice)
                                             {
                                                 return toolui::matchesSearch(choice.text, query);
                                             }))
                        continue;
                    results.push_back(id);
                    rows.push_back({id, id, id == displayedNode});
                }
            }
            outline.sync(context, rows);
        }
        const bool showIssues =
            draft && !draft->issues.empty() && editor.error.empty() && !confirmReload && !canvas.linking();
        const bool  alert    = !editor.error.empty() || confirmReload || showIssues;
        const bool  multiple = showIssues && draft->issues.size() > 1;
        std::string description;
        if (showIssues)
        {
            if (changed || issueIndex >= draft->issues.size())
                issueIndex = 0;
            const auto& problem = draft->issues[issueIndex];
            description         = std::to_string(issueIndex + 1) + "/" + std::to_string(draft->issues.size()) +
                                  (problem.warning ? "   Warning   /   " : "   Error   /   ") +
                                  (problem.nodeId.empty() ? "" : problem.nodeId + "   /   ") + problem.message;
            if (problem.nodeId.empty())
                description += ". Select a card and use Set start";
        }
        else
            issueIndex = 0;
        place(issue.root(), left + 10, height - 34, width - left - 20 - (multiple ? 120 : 0), 32);
        place(nextIssue.root(), width - 124, height - 34, 114, 32);
        syncToolButton(context, issue, showIssues, description, true, false, ToolButtonStyle::Action, true);
        syncToolButton(context, nextIssue, multiple, "Next issue", true, false, ToolButtonStyle::Inspect);
        place(message.root(), left + 10, height - 36, width - left - 20, 36);
        message.setVisible(context, !editor.error.empty());
        message.setText(context, editor.error);
        syncToolButton(context,
                       start,
                       true,
                       "Start",
                       draft && draft->document.graph.nodes.contains(draft->document.graph.startNode),
                       false,
                       ToolButtonStyle::Change);
        syncToolButton(context, fit, true, "Fit", draft, false, ToolButtonStyle::Inspect);
        syncToolButton(context, arrange, true, "Arrange", draft, false, ToolButtonStyle::Change);
        syncToolButton(context, add, true, "+ Node", draft, false, ToolButtonStyle::Add);
        syncToolButton(context, undo, true, "Undo", draft && draft->canRestore(false), false, ToolButtonStyle::Change);
        syncToolButton(context, redo, true, "Redo", draft && draft->canRestore(true), false, ToolButtonStyle::Change);
        syncToolButton(context,
                       reload,
                       true,
                       confirmReload ? "Discard" : "Reload",
                       !editor.selected.empty(),
                       false,
                       ToolButtonStyle::Action,
                       confirmReload);
        syncToolButton(context, save, true, "Save", valid, dirty, ToolButtonStyle::Change);
        syncToolButton(context, inspect, true, "Edit", draft, inspecting, ToolButtonStyle::Inspect);
        title.setVisible(context, !compact || (!alert && !canvas.linking() && !selecting));
        title.setText(context,
                      draft ? draft->document.graph.id + "    /    " + toolui::fixed(draft->zoom * 100, 0) + "%" +
                                  (dirty   ? "    * Draft"
                                   : saved ? "    Saved"
                                           : "")
                            : "Dialogue");
        hint.setVisible(context,
                        draft && !showIssues && editor.error.empty() &&
                            (!compact || confirmReload || canvas.linking() || selecting));
        if (confirmReload)
            hint.setText(context, "Discard unsaved edits? Click Discard to reload or click elsewhere to cancel.");
        else if (selecting)
            hint.setText(context, "Click cards to add or remove them from the selection. Copy keeps internal links.");
        else if (canvas.linking())
            hint.setText(context, "Drop on a node to link   /   Drop on empty space to disconnect   /   Esc to cancel");
        else
            hint.setText(
                context,
                "Drag to pan   /   Wheel to zoom   /   Drag a right port to link   /   Save writes to the source file");
    }

    void DialoguePane::onEvent(ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue&, const ToolShellView&)
    {
        if (event.phase != UiEventPhase::Target)
            return;
        auto* draft = editor.current();
        if (draft && (event.type == UiEventType::FocusLost || event.type == UiEventType::NavigationSubmit))
            draft->finishTyping();
        if ((event.type == UiEventType::PointerDown || event.type == UiEventType::NavigationSubmit) &&
            event.target != reload.root())
        {
            confirmReload = false;
            if (draft)
                editor.error.clear();
        }
        for (auto* control : {&newGraph, &rename, &selectCards, &copy, &paste, &apply, &cancel})
            control->onEvent(context, event);
        if (newGraph.consumePressed())
        {
            form = Form::NewGraph;
            inputPath.clear();
            inputId.clear();
            editor.error.clear();
            return;
        }
        if (rename.consumePressed() && draft)
        {
            form    = Form::Rename;
            inputId = draft->selection;
            return;
        }
        if (form != Form::None)
        {
            fileName.onEvent(context, event);
            identifier.onEvent(context, event);
            if (fileName.consumeTextChanged())
                inputPath = fileName.text();
            if (identifier.consumeTextChanged())
                inputId = identifier.text();
            if (apply.consumePressed())
            {
                if (form == Form::NewGraph)
                {
                    editor.create(inputPath, inputId);
                    if (!editor.error.empty())
                        return;
                    saved = false;
                }
                else if (draft)
                {
                    if (inputId.find_first_not_of(" \t\r\n") == std::string::npos ||
                        (draft->selection != inputId && draft->document.graph.nodes.contains(inputId)))
                    {
                        editor.error = "Choose a nonblank, unique node ID";
                        return;
                    }
                    draft->rename(inputId);
                }
                form = Form::None;
                query.clear();
                refreshOutline = true;
                canvas.cancel();
                return;
            }
            if (cancel.consumePressed())
            {
                form = Form::None;
                editor.error.clear();
                return;
            }
            if (event.target == fileName.root() || event.target == identifier.root() || event.target == apply.root() ||
                event.target == cancel.root())
                return;
            if (event.type == UiEventType::PointerDown || event.type == UiEventType::NavigationSubmit)
                form = Form::None;
        }
        if (event.target == canvas.root())
        {
            canvas.onEvent(context, event);
            return;
        }
        search.onEvent(context, event);
        if (search.consumeTextChanged())
        {
            query          = search.text();
            refreshOutline = true;
            return;
        }
        files.onEvent(context, event);
        std::size_t index = 0;
        if (files.consumeRowPressed(index) && index < displayedFiles.size())
        {
            canvas.cancel();
            editor.open(displayedFiles[index]);
            saved = confirmReload = false;
            query.clear();
            refreshOutline = true;
            return;
        }
        reload.onEvent(context, event);
        if (reload.consumePressed())
        {
            if (draft && draft->dirty() && !confirmReload)
            {
                confirmReload = true;
                return;
            }
            editor.open(editor.selected, true);
            query.clear();
            canvas.cancel();
            saved = confirmReload = false;
            refreshOutline        = true;
            return;
        }
        if (!draft)
            return;
        const auto      bounds  = context.document.findNode(canvas.root())->computedLayout.bounds;
        const auto&     metrics = context.document.surfaceMetrics();
        const glm::vec2 size{bounds.width * metrics.pixelWidth(), bounds.height * metrics.pixelHeight()};
        issue.onEvent(context, event);
        nextIssue.onEvent(context, event);
        const bool advance = nextIssue.consumePressed();
        if ((issue.consumePressed() || advance) && !draft->issues.empty())
        {
            issueIndex = (issueIndex + (advance ? 1 : 0)) % draft->issues.size();
            draft->focus(draft->issues[issueIndex].nodeId, size);
            canvas.cancel();
            return;
        }
        outline.onEvent(context, event);
        for (auto* control : {&start, &fit, &arrange, &add, &undo, &redo, &save, &inspect})
            control->onEvent(context, event);
        if (selectCards.consumePressed())
        {
            if (draft->marked)
                draft->marked.reset();
            else
            {
                draft->marked.emplace();
                if (!draft->selection.empty())
                    draft->marked->insert(draft->selection);
            }
        }
        else if (copy.consumePressed())
        {
            editor.clipboard = draft->copy();
            draft->marked.reset();
        }
        else if (paste.consumePressed())
        {
            if ((editor.clipboard.mode == vn::DialogueMode::Ambient) !=
                (draft->presentation.mode == vn::DialogueMode::Ambient))
            {
                editor.error = "Ambient speech can only be copied between Ambient conversations";
                return;
            }
            draft->insertCards(editor.clipboard, size);
            query.clear();
        }
        else if (outline.consumeRowPressed(index) && index < results.size())
            draft->focus(results[index], size);
        else if (start.consumePressed())
            draft->focus(draft->document.graph.startNode, size);
        else if (fit.consumePressed())
            draft->fit(size);
        else if (arrange.consumePressed())
        {
            draft->checkpoint();
            draft->arrange(false);
            draft->fit(size);
        }
        else if (add.consumePressed())
        {
            DialogueBranch branch;
            branch.cards.emplace_back();
            draft->insertCards(std::move(branch), size);
            query.clear();
        }
        else if (undo.consumePressed())
            draft->restore(false);
        else if (redo.consumePressed())
            draft->restore(true);
        else if (save.consumePressed())
        {
            editor.save();
            saved = editor.error.empty();
        }
        else if (inspect.consumePressed())
            inspecting = !inspecting;
        else if (!inspector.edit(context, event, *draft, size))
            return;
        confirmReload  = false;
        refreshOutline = true;
        canvas.cancel();
    }

    void DialoguePane::destroy(ui::UiWidgetContext& context)
    {
        files.destroy(context);
        outline.destroy(context);
        title.destroy(context);
        hint.destroy(context);
        message.destroy(context);
        issue.destroy(context);
        nextIssue.destroy(context);
        search.destroy(context);
        fileName.destroy(context);
        identifier.destroy(context);
        for (auto* control : {&newGraph, &rename, &selectCards, &copy, &paste, &apply, &cancel})
            control->destroy(context);
        inspector.destroy(context);
        for (auto* control : {&start, &fit, &arrange, &add, &undo, &redo, &reload, &save, &inspect})
            control->destroy(context);
        canvas.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
