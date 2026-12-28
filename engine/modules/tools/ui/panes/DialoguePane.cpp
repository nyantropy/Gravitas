#include "DialoguePane.h"

#include <algorithm>
#include <array>
#include <exception>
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
          editor(session), inspector(session.catalog), preview(session.catalog, session.dialoguePreview),
          playback(preview), canvas(session, preview)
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
        previewButton.build(context, content(), button("Preview", fill, ToolTheme::buttonTextScale));
        restart.build(context, content(), button("Restart", fill, ToolTheme::buttonTextScale));
        playtest.build(context, content(), button("Play in game", fill, ToolTheme::buttonTextScale));
        playback.build(context, content(), font);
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
            confirmPlaytest = false;
            return;
        }
        const auto& metrics = context.document.surfaceMetrics();
        const float width   = metrics.pixelWidth();
        const float height  = std::max(1.0f, (1 - view.topBarHeight) * metrics.pixelHeight());
        const float left    = std::min(276.0f, width * .23f);
        auto*       draft   = editor.current();
        if (draft && !context.ui.hasTextInputFocus())
            draft->finishTyping();
        if (preview.active() && (!draft || editor.selected != displayedFile))
        {
            stopPreview();
            canvas.cancel();
        }
        const bool       playing = preview.active();
        const float      right   = (playing || inspecting) && draft ? std::clamp(width * .24f, 284.f, 386.f) : 0;
        const float      tools   = std::min(playing ? 480.f : 818.f, width - left);
        const std::array controls{&previewButton, &start, &fit, &arrange, &add, &undo, &redo, &reload, &save, &inspect};
        const std::array previewControls{&fit, &restart, &playtest, &previewButton};
        const float      slot  = tools / (playing ? previewControls.size() : controls.size());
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
        float      x       = width - tools;
        const auto toolbar = [&](const auto& buttons)
        {
            for (auto* control : buttons)
            {
                place(control->root(), x, 8, slot - 5, 34);
                x += slot;
            }
        };
        if (playing)
            toolbar(previewControls);
        else
            toolbar(controls);
        const auto extent = glm::max(glm::vec2(1), glm::vec2(width - left - right, height - 86));
        canvas.sync(context, toolui::rect(left / width, 50 / height, extent.x / width, extent.y / height), extent);
        const auto panel = toolui::rect(1 - right / width, 50 / height, right / width, extent.y / height);
        inspector.sync(context, panel, !playing && inspecting ? draft : nullptr);
        playback.sync(context, toolui::rect(0, 0, left / width, 1), panel, draft);
        ui::setWidgetState(context, rail, !playing, !playing, !playing);
        syncToolButton(context,
                       previewButton,
                       true,
                       playing ? "Stop preview" : "Preview",
                       draft && !draft->selection.empty(),
                       playing);
        syncToolButton(context, restart, playing, "Restart", true, false);
        syncToolButton(context,
                       playtest,
                       playing,
                       confirmPlaytest ? "Run live" : "Play in game",
                       true,
                       false,
                       ToolButtonStyle::Action,
                       confirmPlaytest);
        place(message.root(), left + 10, height - 36, width - left - 20, 36);
        message.setVisible(context, !editor.error.empty() || confirmPlaytest);
        message.setText(
            context,
            confirmPlaytest
                ? "Run from the graph start with real game state? Actions can change progress, trade or start combat."
                : editor.error);
        if (playing)
        {
            for (auto* control : {&start, &arrange, &add, &undo, &redo, &reload, &save, &inspect})
                control->setVisible(context, false);
            syncToolButton(context, fit, true, "Fit", true, false);
            title.setVisible(context, !compact);
            title.setText(context, "Preview   /   " + draft->document.graph.id);
            hint.setVisible(context, editor.error.empty() && !confirmPlaytest);
            hint.setText(context,
                         "Isolated preview   /   Green shows the route taken   /   Restart from " + draft->selection);
            return;
        }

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
        const bool alert = !editor.error.empty() || confirmReload;
        syncToolButton(context, start, true, "Start", draft, false);
        syncToolButton(context, fit, true, "Fit", draft, false);
        syncToolButton(context, arrange, true, "Arrange", draft, false);
        syncToolButton(context, add, true, "+ Node", draft, false);
        syncToolButton(context, undo, true, "Undo", draft && draft->canRestore(false), false);
        syncToolButton(context, redo, true, "Redo", draft && draft->canRestore(true), false);
        syncToolButton(context,
                       reload,
                       true,
                       confirmReload ? "Discard" : "Reload",
                       !editor.selected.empty(),
                       false,
                       ToolButtonStyle::Action,
                       confirmReload);
        syncToolButton(context, save, true, "Save", draft, dirty);
        syncToolButton(context, inspect, true, "Edit", draft, inspecting);
        title.setVisible(context, !compact || (!alert && !canvas.linking()));
        title.setText(context,
                      draft ? draft->document.graph.id + "    /    " + toolui::fixed(draft->zoom * 100, 0) + "%" +
                                  (dirty   ? "    * Draft"
                                   : saved ? "    Saved"
                                           : "")
                            : "Dialogue");
        hint.setVisible(context, draft && editor.error.empty() && (!compact || confirmReload || canvas.linking()));
        if (confirmReload)
            hint.setText(context, "Discard unsaved edits? Click Discard to reload or click elsewhere to cancel.");
        else if (canvas.linking())
            hint.setText(context, "Drop on a node to link   /   Drop on empty space to disconnect   /   Esc to cancel");
        else
            hint.setText(
                context,
                "Drag to pan   /   Wheel to zoom   /   Drag a right port to link   /   Save writes to the source file");
    }

    void DialoguePane::onEvent(ui::UiWidgetContext& context,
                               UiEvent&             event,
                               ToolCommandQueue&    commands,
                               const ToolShellView&)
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
            if (event.target != playtest.root())
                confirmPlaytest = false;
            if (draft)
                editor.error.clear();
        }
        if (event.target == canvas.root())
        {
            canvas.onEvent(context, event);
            return;
        }
        const auto      bounds  = context.document.findNode(canvas.root())->computedLayout.bounds;
        const auto&     metrics = context.document.surfaceMetrics();
        const glm::vec2 size{bounds.width * metrics.pixelWidth(), bounds.height * metrics.pixelHeight()};
        previewButton.onEvent(context, event);
        try
        {
            if (previewButton.consumePressed() && draft && !draft->selection.empty())
            {
                confirmPlaytest = false;
                canvas.cancel();
                if (preview.active())
                    stopPreview();
                else
                {
                    editPan  = draft->pan;
                    editZoom = draft->zoom;
                    draft->finishTyping();
                    playback.restart(context, *draft);
                    draft->zoom = 1;
                }
                return;
            }
            if (preview.active() && draft)
            {
                fit.onEvent(context, event);
                playtest.onEvent(context, event);
                restart.onEvent(context, event);
                if (playtest.consumePressed())
                {
                    if (confirmPlaytest)
                    {
                        ToolCommand request(ToolCommandType::Playtest);
                        request.value = editor.selected;
                        commands.push(std::move(request));
                    }
                    confirmPlaytest = !confirmPlaytest;
                    return;
                }
                if (fit.consumePressed())
                    draft->fit(size);
                else if (restart.consumePressed())
                    playback.restart(context, *draft);
                else if (!playback.edit(context, event, *draft))
                    return;
                canvas.cancel();
                return;
            }
        }
        catch (const std::exception& failure)
        {
            editor.error = failure.what();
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
        outline.onEvent(context, event);
        for (auto* control : {&start, &fit, &arrange, &add, &undo, &redo, &save, &inspect})
            control->onEvent(context, event);
        if (outline.consumeRowPressed(index) && index < results.size())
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
            draft->addNode(false, size);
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

    void DialoguePane::stopPreview()
    {
        if (!preview.active())
            return;
        if (auto* draft = editor.current(); draft && editor.selected == displayedFile)
        {
            draft->pan  = editPan;
            draft->zoom = editZoom;
        }
        preview.stop();
        confirmPlaytest = false;
    }

    void DialoguePane::destroy(ui::UiWidgetContext& context)
    {
        files.destroy(context);
        outline.destroy(context);
        title.destroy(context);
        hint.destroy(context);
        message.destroy(context);
        search.destroy(context);
        inspector.destroy(context);
        playback.destroy(context);
        stopPreview();
        previewButton.destroy(context);
        playtest.destroy(context);
        restart.destroy(context);
        for (auto* control : {&start, &fit, &arrange, &add, &undo, &redo, &reload, &save, &inspect})
            control->destroy(context);
        canvas.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
