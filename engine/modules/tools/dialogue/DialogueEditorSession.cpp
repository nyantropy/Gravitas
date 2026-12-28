#include "DialogueEditorSession.h"

#include <algorithm>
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

    DialogueEditorSession::DialogueEditorSession(std::filesystem::path directory) : root(std::move(directory))
    {
        if (root.empty())
            error = "No dialogue directory configured";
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
            if (draft.dirty && std::ranges::find(files, file) == files.end())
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

    void DialogueEditorSession::open(const std::string& file)
    {
        selected = file;
        error.clear();
        if (drafts.contains(file))
            return;

        try
        {
            DialogueDraft draft;
            draft.document = dialogue::DialogueGraphDocument::load(root / file);
            draft.arrange(true);
            draft.selection = draft.document.graph.startNode;
            draft.pan -= draft.document.positions.at(draft.selection);
            drafts.emplace(file, std::move(draft));
        }
        catch (const std::exception& failure)
        {
            error = failure.what();
        }
    }

    DialogueDraft* DialogueEditorSession::current()
    {
        const auto found = drafts.find(selected);
        return found == drafts.end() ? nullptr : &found->second;
    }
} // namespace gts::tools
