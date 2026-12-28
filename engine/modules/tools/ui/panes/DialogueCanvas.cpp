#include "DialogueCanvas.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

#include "DialogueOperations.h"
#include "EngineToolUiHelpers.h"
#include "ToolStringUtils.h"
#include "ToolTheme.h"
#include "UiEvent.h"
#include "UiSurfaceMetrics.h"
#include "UiSystem.h"

namespace gts::tools
{
    namespace
    {
        constexpr float Width  = DialogueDraft::Width;
        constexpr float Body   = DialogueDraft::BodyHeight;
        constexpr float Row    = DialogueDraft::RowHeight;
        constexpr float InputY = 18;

        float outputY(std::size_t row)
        {
            return Body + (static_cast<float>(row) + 0.5f) * Row;
        }
    } // namespace

    DialogueCanvas::DialogueCanvas(DialogueEditorSession& session, const DialoguePreview& inPreview)
        : editor(session), preview(inPreview)
    {
    }

    void DialogueCanvas::build(ui::UiWidgetContext& context, UiHandle parent, BitmapFont* inFont)
    {
        font       = inFont;
        rootHandle = context.ui.createNode(context.surface, UiNodeType::Rect, parent);
        ui::setWidgetState(context, rootHandle, true, true, true);
        toolui::setRectPayload(context.ui, context.surface, rootHandle, ToolTheme::viewportBackground);
        UiDragSourceDesc source;
        source.startThreshold = 0;
        source.allowDrop      = false;
        context.ui.registerDragSource(context.surface, rootHandle, source);
        strokes = context.ui.createNode(context.surface, UiNodeType::Container, rootHandle);
        context.ui.setLayout(context.surface, strokes, ui::fillLayout());
        ui::setWidgetState(context, strokes, true, true, false);
    }

    void DialogueCanvas::cancel()
    {
        drag = Drag::None;
        destination.clear();
        redraw = true;
    }

    bool DialogueCanvas::linking() const
    {
        return drag == Drag::Link;
    }

    glm::vec2 DialogueCanvas::position(const DialogueDraft& draft, const std::string& id) const
    {
        auto point = draft.pan + draft.document.positions.at(id) * draft.zoom;
        if (drag == Drag::Pan || (drag == Drag::Move && id == draft.selection))
            point += pointer - press;
        return point;
    }

    std::string DialogueCanvas::hit(const DialogueDraft& draft, glm::vec2 point) const
    {
        if (point.x < 0 || point.y < 0 || point.x >= size.x || point.y >= size.y)
            return {};
        for (auto it = draft.order.rbegin(); it != draft.order.rend(); ++it)
        {
            const auto  local = (point - position(draft, *it)) / draft.zoom;
            const auto& node  = draft.document.graph.nodes.at(*it);
            if (local.x >= -10 && local.x <= Width + 10 && local.y >= 0 && local.y <= DialogueDraft::height(node))
                return *it;
        }
        return {};
    }

    void DialogueCanvas::onEvent(ui::UiWidgetContext& context, UiEvent& event)
    {
        if (event.phase != UiEventPhase::Target)
            return;
        auto* draft = editor.current();
        if (!draft)
            return;
        const auto      bounds = context.document.findNode(rootHandle)->computedLayout.bounds;
        const glm::vec2 point =
            size * glm::vec2((event.pointerX - bounds.x) / bounds.width, (event.pointerY - bounds.y) / bounds.height);
        switch (event.type)
        {
        case UiEventType::PointerWheel:
        {
            if (drag != Drag::None)
                return;
            const float scale = std::clamp(draft->zoom * std::pow(1.15f, event.scrollY), 0.01f, 2.0f);
            draft->pan        = point - (point - draft->pan) * (scale / draft->zoom);
            draft->zoom       = scale;
            break;
        }
        case UiEventType::DragStart:
        {
            press = pointer = point;
            if (preview.active())
            {
                drag = Drag::Pan;
                break;
            }
            draft->selection = hit(*draft, point);
            if (draft->selection.empty())
            {
                drag = Drag::Pan;
                break;
            }
            const auto& node  = draft->document.graph.nodes.at(draft->selection);
            const auto  local = (point - position(*draft, node.id)) / draft->zoom;
            drag              = Drag::Move;
            if (!node.end && local.x >= Width - 25 && local.y >= Body)
            {
                output = std::min(static_cast<std::size_t>((local.y - Body) / Row), DialogueDraft::rows(node) - 1);
                if (output < node.choices.size() && dialogueHandoff(editor.catalog, node.choices[output]))
                    drag = Drag::None;
                else
                    drag = Drag::Link;
            }
            break;
        }
        case UiEventType::DragMove:
            pointer = point;
            if (linking())
                destination = hit(*draft, point);
            break;
        case UiEventType::DragEnd:
        {
            const auto delta = point - press;
            if (drag == Drag::Pan)
                draft->pan += delta;
            else if (drag == Drag::Move && delta != glm::vec2(0))
            {
                draft->checkpoint();
                draft->document.positions.at(draft->selection) += delta / draft->zoom;
            }
            else if (linking() && glm::length(delta) > 5 && point.x >= 0 && point.x < size.x && point.y >= 0 &&
                     point.y < size.y)
            {
                auto&      node   = draft->document.graph.nodes.at(draft->selection);
                auto&      target = output < node.choices.size() ? node.choices[output].targetNode : node.nextNode;
                const auto next   = hit(*draft, point);
                if (next != target)
                {
                    draft->checkpoint();
                    target = next;
                    draft->updateLoops();
                }
            }
            cancel();
            break;
        }
        case UiEventType::DragCancel:
            cancel();
            break;
        default:
            return;
        }
        redraw = true;
        event.consume();
    }

    void DialogueCanvas::sync(ui::UiWidgetContext& context, const UiLayoutSpec& layout, glm::vec2 pixels)
    {
        auto clipped     = layout;
        clipped.clipMode = UiClipMode::ClipChildren;
        context.ui.setLayout(context.surface, rootHandle, clipped);
        if (file != editor.selected)
        {
            cancel();
            file = editor.selected;
        }
        if (!redraw && size == pixels)
            return;
        size        = pixels;
        redraw      = false;
        auto* draft = editor.current();
        if (draft && preview.active() && centered != preview.current)
        {
            const auto& node = draft->document.graph.nodes.at(preview.current);
            draft->pan = size * .5f -
                         (draft->document.positions.at(node.id) + glm::vec2(Width, DialogueDraft::height(node)) * .5f) *
                             draft->zoom;
        }
        centered              = preview.current;
        const auto& metrics   = context.document.surfaceMetrics();
        std::size_t usedLines = 0;
        std::size_t usedCards = 0;
        const auto  line      = [&](glm::vec2 a, glm::vec2 b, UiColor color, float thickness)
        {
            if (usedLines == lines.size())
            {
                const auto handle = context.ui.createNode(context.surface, UiNodeType::Line, strokes);
                lines.push_back(handle);
                context.ui.setLayout(context.surface, handle, ui::fillLayout());
            }
            const auto handle = lines[usedLines++];
            ui::setWidgetState(context, handle, true, false, false);
            a /= size;
            b /= size;
            context.ui.setPayload(
                context.surface, handle, UiLineData{{a.x, a.y}, {b.x, b.y}, color, metrics.normalizedWidth(thickness)});
        };
        // Keep the grid and wires below the cards even when a new route needs extra segments.
        if (draft)
        {
            const float zoom   = draft->zoom;
            const auto& graph  = draft->document.graph;
            const float gap    = std::max(28.f, zoom * 64);
            const auto  offset = draft->pan + (drag == Drag::Pan ? pointer - press : glm::vec2(0));
            for (float x = std::fmod(offset.x, gap); x < size.x; x += gap)
                line({x, 0}, {x, size.y}, ToolTheme::panelInset, 1);
            for (float y = std::fmod(offset.y, gap); y < size.y; y += gap)
                line({0, y}, {size.x, y}, ToolTheme::panelInset, 1);

            for (const auto& id : draft->order)
            {
                const auto& node  = graph.nodes.at(id);
                const auto  p     = position(*draft, id);
                const auto  count = DialogueDraft::rows(node);
                for (std::size_t i = 0; i < count; ++i)
                {
                    const auto* choice  = i < node.choices.size() ? &node.choices[i] : nullptr;
                    const auto* handoff = choice ? dialogueHandoff(editor.catalog, *choice) : nullptr;
                    const auto& target  = handoff && handoff->returnGraphId == graph.id ? graph.startNode
                                          : choice                                      ? choice->targetNode
                                                                                        : node.nextNode;
                    const auto  from    = p + glm::vec2(Width, outputY(i)) * zoom;
                    if (linking() && id == draft->selection && output == i)
                    {
                        line(from, pointer, ToolTheme::focus, 3);
                        continue;
                    }
                    if (target.empty())
                        continue;
                    const auto  to       = position(*draft, target) + glm::vec2(0, InputY) * zoom;
                    const auto& cursor   = preview.active() ? preview.current : draft->selection;
                    const bool  active   = id == cursor || target == cursor;
                    const bool  loop     = draft->loops.contains({id, i});
                    const bool  traced   = preview.route.contains({id, i});
                    const auto  color    = traced || (handoff && !preview.active()) ? ToolTheme::success
                                           : loop                                   ? ToolTheme::warning
                                           : active                                 ? ToolTheme::focus
                                                                                    : ToolTheme::info;
                    const float weight   = traced ? 5 : active ? 3 : 2;
                    const float stagger  = static_cast<float>(i % 4) * 10;
                    const float distance = (to.x - from.x) / zoom;
                    if (!loop && distance > 40 && distance < Width)
                    {
                        const float bend = (to.x + from.x) * .5f + stagger * zoom;
                        line(from, {bend, from.y}, color, weight);
                        line({bend, from.y}, {bend, to.y}, color, weight);
                        line({bend, to.y}, to, color, weight);
                    }
                    else
                    {
                        // Route around intervening cards. Stagger branches in the gap between rows.
                        const float right = from.x + (30 + stagger) * zoom;
                        const float left  = to.x - (loop ? 54 : 30) * zoom;
                        const bool  below = loop || (distance >= Width && std::abs(to.y - p.y - InputY * zoom) < 1);
                        const float lane = below
                                               ? p.y + (DialogueDraft::height(node) + (loop ? 48 : 22) + stagger) * zoom
                                               : to.y - (InputY + 36 - stagger) * zoom;
                        line(from, {right, from.y}, color, weight);
                        line({right, from.y}, {right, lane}, color, weight);
                        line({right, lane}, {left, lane}, color, weight);
                        line({left, lane}, {left, to.y}, color, weight);
                        line({left, to.y}, to, color, weight);
                    }
                    line(to + glm::vec2(-16, -5) * zoom, to - glm::vec2(6, 0) * zoom, color, weight);
                    line(to + glm::vec2(-16, 5) * zoom, to - glm::vec2(6, 0) * zoom, color, weight);
                }
            }

            constexpr std::array colors{
                ToolTheme::focus, ToolTheme::curveViolet, ToolTheme::curveGreen, ToolTheme::curveYellow};
            std::map<std::string, std::size_t> speakers;
            for (const auto& id : draft->order)
            {
                const auto& node   = graph.nodes.at(id);
                const auto  p      = position(*draft, id);
                const auto  height = DialogueDraft::height(node);
                const bool  first  = id == graph.startNode;
                UiColor     accent = ToolTheme::mutedText;
                if (first)
                    accent = ToolTheme::success;
                else if (node.end)
                    accent = ToolTheme::warning;
                else if (!node.speaker.empty())
                {
                    const auto speaker = speakers.try_emplace(node.speaker, speakers.size()).first;
                    accent             = colors[speaker->second % colors.size()];
                }
                if (usedCards == cards.size())
                    cards.emplace_back(context, rootHandle, font);
                auto&      card   = cards[usedCards++];
                const auto origin = p / size;
                const auto extent = glm::vec2(Width, height) * zoom / size;
                context.ui.setLayout(
                    context.surface, card.root(), toolui::rect(origin.x, origin.y, extent.x, extent.y));
                card.sync(context, *draft, editor.catalog, node, preview, accent, id == destination);
            }
        }
        for (std::size_t i = usedLines; i < lines.size(); ++i)
            ui::setWidgetState(context, lines[i], false, false, false);
        while (cards.size() > usedCards)
        {
            cards.back().destroy(context);
            cards.pop_back();
        }
    }

    UiHandle DialogueCanvas::Card::addShape(ui::UiWidgetContext& context, UiNodeType type)
    {
        const auto handle = context.ui.createNode(context.surface, type, rootHandle);
        ui::setWidgetState(context, handle, true, false, false);
        if (type == UiNodeType::Text)
            context.ui.setTextFont(context.surface, handle, font);
        return handle;
    }

    DialogueCanvas::Card::Card(ui::UiWidgetContext& context, UiHandle parent, BitmapFont* inFont) : font(inFont)
    {
        rootHandle = context.ui.createNode(context.surface, UiNodeType::Rect, parent);
        ui::setWidgetState(context, rootHandle, true, false, false);
        stripe     = addShape(context, UiNodeType::Rect);
        speaker    = addShape(context, UiNodeType::Text);
        identifier = addShape(context, UiNodeType::Text);
        body       = addShape(context, UiNodeType::Text);
        input      = addShape(context, UiNodeType::Circle);
    }

    void DialogueCanvas::Card::sync(ui::UiWidgetContext&          context,
                                    const DialogueDraft&          draft,
                                    const DialogueToolCatalog&    catalog,
                                    const dialogue::DialogueNode& node,
                                    const DialoguePreview&        playback,
                                    UiColor                       accent,
                                    bool                          destination)
    {
        const auto count = DialogueDraft::rows(node);
        while (outputs.size() < count)
        {
            auto& row      = outputs.emplace_back();
            row.background = addShape(context, UiNodeType::Rect);
            row.caption    = addShape(context, UiNodeType::Text);
            row.detail     = addShape(context, UiNodeType::Text);
            row.badge      = addShape(context, UiNodeType::Text);
            row.port       = addShape(context, UiNodeType::Circle);
        }
        while (outputs.size() > count)
        {
            const auto& row = outputs.back();
            for (auto handle : {row.background, row.caption, row.detail, row.badge, row.port})
                context.ui.removeNode(context.surface, handle);
            outputs.pop_back();
        }

        const auto& id       = node.id;
        const bool  selected = id == (playback.active() ? playback.current : draft.selection);
        const bool  first    = id == draft.document.graph.startNode;
        const float zoom     = draft.zoom;
        const float height   = DialogueDraft::height(node);
        const auto  place    = [&](UiHandle handle, float x, float y, float w, float h)
        {
            context.ui.setLayout(context.surface, handle, toolui::rect(x / Width, y / height, w / Width, h / height));
        };
        const auto text = [&](UiHandle           handle,
                              const std::string& value,
                              float              x,
                              float              y,
                              float              w,
                              float              h,
                              float              fontSize,
                              UiColor            color,
                              UiHorizontalAlign  align    = UiHorizontalAlign::Left,
                              int                maxLines = 1)
        {
            UiTextData data;
            data.text            = value;
            data.fontSizePixels  = fontSize * zoom;
            data.color           = color;
            data.wrapMode        = UiTextWrapMode::Word;
            data.maxLines        = maxLines;
            data.horizontalAlign = align;
            data.verticalAlign   = UiVerticalAlign::Middle;
            place(handle, x, y, w, h);
            context.ui.setPayload(context.surface, handle, data);
        };
        const auto socket = [&](UiHandle handle, float x, float y, UiColor color)
        {
            place(handle, x - 7, y - 7, 14, 14);
            context.ui.setPayload(context.surface, handle, UiCircleData{color});
        };

        const bool visited = playback.visited.contains(id);
        const auto border  = destination ? ToolTheme::success
                             : selected  ? ToolTheme::accent
                             : visited   ? ToolTheme::success
                                         : ToolTheme::border;
        toolui::setPanelPayload(context.ui,
                                context.surface,
                                rootHandle,
                                ToolTheme::cardBackground,
                                border,
                                selected && playback.active()        ? 4
                                : selected || destination || visited ? 2
                                                                     : 1,
                                {},
                                {},
                                8 * zoom);
        place(stripe, 10, 9, 4, 18);
        toolui::setRectPayload(context.ui, context.surface, stripe, accent);
        std::string heading = node.speaker.empty() ? "Narration" : node.speaker;
        if (playback.active() && selected)
            heading = "NOW  " + node.speaker;
        else if (first)
            heading = "START  " + node.speaker;
        else if (node.end)
            heading = "END";
        text(speaker, heading, 22, 0, 116, 36, 16, accent);
        text(identifier, toolui::compact(id, 17), 142, 0, 132, 36, 13, ToolTheme::mutedText, UiHorizontalAlign::Right);
        std::string preview = node.text;
        if (preview.empty() && !node.onEnterActions.empty())
        {
            const auto& action = node.onEnterActions.front();
            const auto* spec   = findOperation(catalog.actions, action.id);
            preview            = spec ? spec->label : action.id;
        }
        text(body, preview, 14, 34, Width - 28, 68, 16, ToolTheme::text, UiHorizontalAlign::Left, 3);
        socket(input, 0, InputY, ToolTheme::mutedText);
        for (std::size_t i = 0; i < outputs.size(); ++i)
        {
            const auto& row     = outputs[i];
            const auto* choice  = i < node.choices.size() ? &node.choices[i] : nullptr;
            const auto& target  = choice ? choice->targetNode : node.nextNode;
            const float y       = outputY(i);
            const bool  loop    = draft.loops.contains({id, i});
            const auto* handoff = choice ? dialogueHandoff(catalog, *choice) : nullptr;
            const auto  color   = handoff                  ? ToolTheme::success
                                  : target.empty() || loop ? ToolTheme::warning
                                  : choice                 ? ToolTheme::curveViolet
                                                           : ToolTheme::focus;
            place(row.background, 4, y - 22, Width - 8, Row - 4);
            const bool taken = playback.route.contains({id, i});
            toolui::setRectPayload(context.ui,
                                   context.surface,
                                   row.background,
                                   taken      ? ToolTheme::panelInset
                                   : selected ? ToolTheme::buttonActive
                                              : ToolTheme::toolbarGroupBackground);
            std::string caption = node.choices.empty() ? "Continue" : "Fallback";
            if (choice)
                caption = choice->conditions.empty() ? choice->text : "[?] " + choice->text;
            else if (node.end)
                caption = "Immediate end";
            std::string detail;
            if (choice && !choice->conditions.empty())
            {
                const auto& condition = choice->conditions.front();
                const auto* spec      = findOperation(catalog.conditions, condition.id);
                detail                = spec ? spec->label : condition.id;
                if (spec)
                {
                    for (const auto& argument : spec->arguments)
                    {
                        const auto value = condition.args.find(argument.key);
                        if (value != condition.args.end())
                            detail += " " + value->second;
                    }
                }
                if (choice->conditions.size() > 1)
                    detail += " +" + std::to_string(choice->conditions.size() - 1);
            }
            std::string badge;
            if (handoff)
            {
                badge = "RETURN";
                if (detail.empty())
                    detail = handoff->label;
                detail = toolui::compact(detail, 21) + " > " +
                         (handoff->returnGraphId == draft.document.graph.id ? "Start" : handoff->returnGraphId);
            }
            else if (target.empty())
                badge = choice && !choice->actions.empty() ? "ACT + END" : "END";
            else if (loop)
                badge = "LOOP";
            else if (choice && !choice->actions.empty())
                badge = "ACTION";
            const float top = detail.empty() ? y - 12 : y - 22;
            text(row.caption, caption, 14, top, Width - 106, 23, 14, taken ? ToolTheme::success : ToolTheme::text);
            text(row.badge, badge, Width - 97, top, 77, 23, 13, color, UiHorizontalAlign::Right);
            text(row.detail, detail, 14, y, Width - 30, 18, 13, handoff ? ToolTheme::success : ToolTheme::curveViolet);
            ui::setWidgetState(context, row.port, !node.end && !handoff, false, false);
            if (!node.end && !handoff)
                socket(row.port, Width, y, color);
        }
    }
} // namespace gts::tools
