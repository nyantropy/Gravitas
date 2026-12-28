#include "DialogueEditorSession.h"
#include "DialogueOperations.h"
#include "GtsJsonParser.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <unordered_set>
#include <utility>

namespace gts::tools
{
    std::size_t DialogueDraft::rows(const dialogue::DialogueNode& node)
    {
        // A continuation can also be the fallback when no choice is visible.
        if (node.choices.empty())
            return 1;
        const bool fallback = !node.nextNode.empty() || std::ranges::all_of(node.choices,
                                                                            [](const auto& choice)
                                                                            {
                                                                                return !choice.conditions.empty();
                                                                            });
        return node.choices.size() + (fallback ? 1 : 0);
    }

    float DialogueDraft::height(const dialogue::DialogueNode& node)
    {
        return BodyHeight + RowHeight * static_cast<float>(rows(node));
    }

    void DialogueDraft::editText(std::string& field, const std::string& text)
    {
        // Defer recording until the field loses focus so cancelling also preserves the redo branch.
        if (!beforeTyping)
        {
            originalText = field;
            beforeTyping.emplace(document, presentation, order, selection);
        }
        field = text;
        if (field == originalText)
            beforeTyping.reset();
    }

    void DialogueDraft::finishTyping()
    {
        if (beforeTyping)
        {
            history.record(std::move(*beforeTyping));
            beforeTyping.reset();
        }
    }

    bool DialogueDraft::dirty() const
    {
        return beforeTyping.has_value() || history.dirty();
    }

    bool DialogueDraft::canRestore(bool redo) const
    {
        if (beforeTyping)
            return !redo;
        return history.pending(redo) != nullptr;
    }

    void DialogueDraft::checkpoint()
    {
        finishTyping();
        history.record({document, presentation, order, selection});
    }

    void DialogueDraft::restore(bool redo)
    {
        finishTyping();
        if (!history.pending(redo))
            return;
        // A single snapshot per step swaps sides on undo and redo. Navigation stays local to the view.
        auto& snapshot = history.advance(redo);
        std::swap(document, snapshot.document);
        std::swap(presentation, snapshot.presentation);
        order.swap(snapshot.order);
        selection.swap(snapshot.selection);
        updateLoops();
    }

    void DialogueDraft::addNode(bool duplicate, glm::vec2 size)
    {
        auto&                  graph     = document.graph;
        auto&                  positions = document.positions;
        dialogue::DialogueNode node;
        if (duplicate)
            node = graph.nodes.at(selection);
        const auto prefix = duplicate ? selection + "_copy" : std::string("node");
        size_t     number = 1;
        do
        {
            node.id = prefix + "_" + std::to_string(number++);
        } while (graph.nodes.contains(node.id));

        auto point = (size * .5f - pan) / zoom - glm::vec2(Width, height(node)) * .5f;
        if (duplicate)
            point = positions.at(selection) + glm::vec2(0, height(node) + 32);
        // Keep new cards clear of authored positions, even after manual arrangement.
        for (;;)
        {
            float bottom = point.y;
            for (const auto& [id, p] : positions)
            {
                if (std::abs(p.x - point.x) < Width + 24 && p.y < point.y + height(node) + 24)
                    bottom = std::max(bottom, p.y + height(graph.nodes.at(id)) + 24);
            }
            if (bottom == point.y)
                break;
            point.y = bottom;
        }

        checkpoint();
        if (duplicate && presentation.nodes.contains(selection))
            presentation.nodes.emplace(node.id, presentation.nodes.at(selection));
        selection = node.id;
        order.push_back(selection);
        positions.emplace(selection, point);
        graph.nodes.emplace(selection, std::move(node));
        updateLoops();
        focus(selection, size);
    }

    void DialogueDraft::deleteNode()
    {
        auto& graph = document.graph;
        if (selection.empty() || selection == graph.startNode)
            return;
        checkpoint();
        graph.nodes.erase(selection);
        presentation.nodes.erase(selection);
        document.positions.erase(selection);
        std::erase(order, selection);
        for (auto& [id, node] : graph.nodes)
        {
            if (node.nextNode == selection)
                node.nextNode.clear();
            for (auto& choice : node.choices)
                if (choice.targetNode == selection)
                    choice.targetNode.clear();
        }
        selection.clear();
        updateLoops();
    }

    void DialogueDraft::arrange(bool preservePositions)
    {
        const auto& graph = document.graph;
        order.clear();
        std::unordered_set<std::string> seen;
        const auto                      enqueue = [&](const std::string& id)
        {
            if (!id.empty() && seen.insert(id).second)
                order.push_back(id);
        };
        enqueue(graph.startNode);
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            const auto& node = graph.nodes.at(order[i]);
            for (const auto& choice : node.choices)
                enqueue(choice.targetNode);
            enqueue(node.nextNode);
        }
        const auto reachable = order.size();
        for (const auto& [id, node] : graph.nodes)
            enqueue(id);
        std::sort(order.begin() + reachable, order.end());

        updateLoops();

        // Wrap long conversations into reading rows. Keep missing positions below authored cards.
        auto& positions = document.positions;
        float y         = 0;
        if (preservePositions)
        {
            for (const auto& [id, point] : positions)
                y = std::max(y, point.y + height(graph.nodes.at(id)) + 88);
        }
        else
            positions.clear();

        float rowHeight = 0;
        int   column    = 0;
        for (const auto& id : order)
        {
            if (positions.contains(id))
                continue;
            if (column == 4)
            {
                column = 0;
                y += rowHeight + 88;
                rowHeight = 0;
            }
            positions.emplace(id, glm::vec2{column * (Width + 96), y});
            rowHeight = std::max(rowHeight, height(graph.nodes.at(id)));
            ++column;
        }
    }

    void DialogueDraft::updateLoops()
    {
        // Only a link to an ancestor closes a loop. Card placement and joins don't determine this.
        loops.clear();
        std::unordered_set<std::string>                  visited;
        std::unordered_set<std::string>                  path;
        std::vector<std::pair<std::string, std::size_t>> stack;
        for (const auto& root : order)
        {
            if (!visited.insert(root).second)
                continue;
            stack.emplace_back(root, 0);
            path.insert(root);
            while (!stack.empty())
            {
                auto& [id, output] = stack.back();
                const auto& node   = document.graph.nodes.at(id);
                if (output > node.choices.size())
                {
                    path.erase(id);
                    stack.pop_back();
                    continue;
                }
                const auto  index  = output++;
                const auto& target = index < node.choices.size() ? node.choices[index].targetNode : node.nextNode;
                if (path.contains(target))
                    loops.emplace(id, index);
                else if (!target.empty() && visited.insert(target).second)
                {
                    stack.emplace_back(target, 0);
                    path.insert(target);
                }
            }
        }
    }

    void DialogueDraft::fit(glm::vec2 size)
    {
        auto low  = document.positions.begin()->second;
        auto high = low;
        for (const auto& [id, point] : document.positions)
        {
            low  = glm::min(low, point);
            high = glm::max(high, point + glm::vec2(Width, height(document.graph.nodes.at(id))));
        }
        const auto scale = size / (high - low + glm::vec2(136));
        zoom             = std::clamp(std::min(scale.x, scale.y), 0.01f, 1.0f);
        pan              = (size - high * zoom - low * zoom) * 0.5f;
    }

    void DialogueDraft::focus(const std::string& id, glm::vec2 size)
    {
        selection        = id;
        const auto& node = document.graph.nodes.at(id);
        zoom             = 1;
        pan              = (size - glm::vec2(Width, height(node))) * 0.5f - document.positions.at(id);
    }

    DialogueEditorSession::DialogueEditorSession(std::filesystem::path directory, DialogueToolCatalog inCatalog)
        : catalog(std::move(inCatalog)), root(std::move(directory))
    {
        if (root.has_relative_path() && !root.has_filename())
            root = root.parent_path();
        if (catalog.presentationDirectory.empty())
            catalog.presentationDirectory = root.parent_path() / "presentations";
        if (root.empty())
            error = "No dialogue directory configured";
        else if (std::filesystem::weakly_canonical(root) ==
                 std::filesystem::weakly_canonical(catalog.presentationDirectory))
        {
            root.clear();
            error = "Dialogue and presentation directories must be distinct";
        }
    }

    void DialogueEditorSession::refresh()
    {
        if (root.empty() || !listing.refresh({root}))
            return;

        files.clear();
        for (const auto& path : listing.files())
            files.push_back(path.lexically_relative(root).generic_string());
        // Keep an edited document accessible if its source moves during this session.
        for (const auto& [file, draft] : drafts)
        {
            if (draft.dirty() && std::ranges::find(files, file) == files.end())
                files.push_back(file);
        }
        std::ranges::sort(files);
        if (!std::ranges::binary_search(files, selected))
        {
            selected.clear();
            if (files.empty())
                error = "No dialogue graphs in " + root.string();
            else
                open(files.front());
        }
    }

    void DialogueEditorSession::open(const std::string& file, bool reload)
    {
        if (auto* draft = current())
            draft->finishTyping();
        selected = file;
        error.clear();
        if (!reload && drafts.contains(file))
            return;

        try
        {
            DialogueDraft draft;
            draft.sourceTime            = std::filesystem::last_write_time(root / file);
            draft.document              = dialogue::DialogueGraphDocument::load(root / file);
            const auto presentationPath = catalog.presentationDirectory / file;
            if (std::filesystem::exists(presentationPath))
            {
                draft.presentationTime = std::filesystem::last_write_time(presentationPath);
                draft.presentation     = vn::DialoguePresentation::load(presentationPath, draft.document.graph);
            }
            draft.arrange(true);
            draft.selection = draft.document.graph.startNode;
            draft.pan -= draft.document.positions.at(draft.selection);
            drafts.insert_or_assign(file, std::move(draft));
        }
        catch (const std::exception& failure)
        {
            error = failure.what();
        }
    }

    void DialogueEditorSession::save()
    {
        auto* draft = current();
        if (!draft)
            return;
        try
        {
            const auto path             = root / selected;
            const auto presentationPath = catalog.presentationDirectory / selected;
            const bool exists           = std::filesystem::exists(presentationPath);
            if (std::filesystem::last_write_time(path) != draft->sourceTime ||
                exists != draft->presentationTime.has_value() ||
                (exists && std::filesystem::last_write_time(presentationPath) != draft->presentationTime))
            {
                error = "Source file changed on disk. Reload before saving.";
                return;
            }
            draft->finishTyping();
            validateDialogueOperations(catalog, draft->document.graph);
            std::filesystem::create_directories(presentationPath.parent_path());
            const auto previous = exists ? GtsJsonParser::loadFile(presentationPath) : GtsJsonValue{};
            draft->presentation.save(presentationPath, draft->document.graph);
            try
            {
                draft->document.save(path);
            }
            catch (...)
            {
                if (exists)
                {
                    GtsJsonParser::replaceFile(presentationPath, previous);
                    draft->presentationTime = std::filesystem::last_write_time(presentationPath);
                }
                else
                    std::filesystem::remove(presentationPath);
                throw;
            }
            draft->presentationTime = std::filesystem::last_write_time(presentationPath);
            draft->sourceTime       = std::filesystem::last_write_time(path);
            draft->history.markSaved();
            error.clear();
        }
        catch (const std::exception& failure)
        {
            error = failure.what();
        }
    }

    bool DialogueEditorSession::dirty(const std::string& file) const
    {
        const auto found = drafts.find(file);
        return found != drafts.end() && found->second.dirty();
    }

    DialogueDraft* DialogueEditorSession::current()
    {
        const auto found = drafts.find(selected);
        return found == drafts.end() ? nullptr : &found->second;
    }
} // namespace gts::tools
