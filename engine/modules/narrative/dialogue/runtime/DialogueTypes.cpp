#include "DialogueTypes.h"

#include <algorithm>
#include <unordered_set>

namespace gts::dialogue
{
    bool DialogueNode::canContinue() const
    {
        // An unconditional choice prevents the runtime from taking the fallback.
        return !end && std::ranges::all_of(choices,
                                           [](const auto& choice)
                                           {
                                               return !choice.conditions.empty();
                                           });
    }

    void DialogueNode::remapTargets(const std::map<std::string, std::string>& ids, ExternalLinks external)
    {
        const auto remap = [&](std::string& target)
        {
            if (target.empty())
                return;
            if (const auto found = ids.find(target); found != ids.end())
                target = found->second;
            else if (external == ExternalLinks::Disconnect)
                target.clear();
        };
        remap(nextNode);
        for (auto& choice : choices)
            remap(choice.targetNode);
    }

    const DialogueNode* DialogueGraph::findNode(const std::string& nodeId) const
    {
        const auto it = nodes.find(nodeId);
        return it == nodes.end() ? nullptr : &it->second;
    }

    std::vector<DialogueIssue> DialogueGraph::linkIssues() const
    {
        std::vector<DialogueIssue> issues;
        if (!nodes.contains(startNode))
            issues.push_back({{}, "Unknown start node '" + startNode + "'"});
        for (const auto& [key, node] : nodes)
        {
            if (!node.nextNode.empty() && !nodes.contains(node.nextNode))
                issues.push_back({key, "Unknown next node '" + node.nextNode + "'"});
            for (std::size_t i = 0; i < node.choices.size(); ++i)
            {
                const auto& choice = node.choices[i];
                const auto  where  = "Choice " + std::to_string(i + 1);
                if (choice.text.find_first_not_of(" \t\r\n") == std::string::npos)
                    issues.push_back({key, where + " needs text"});
                if (!choice.targetNode.empty() && !nodes.contains(choice.targetNode))
                    issues.push_back({key, where + " links to unknown node '" + choice.targetNode + "'"});
            }
        }
        return issues;
    }

    DialogueTopology DialogueGraph::topology() const
    {
        // Only a link to an ancestor closes a loop. Card placement and joins don't determine this.
        DialogueTopology                                 result;
        std::unordered_set<std::string>                  visited;
        std::unordered_set<std::string>                  path;
        std::vector<std::pair<std::string, std::size_t>> stack;
        const auto                                       visit = [&](const std::string& root)
        {
            if (!nodes.contains(root) || !visited.insert(root).second)
                return;
            stack.emplace_back(root, 0);
            path.insert(root);
            while (!stack.empty())
            {
                auto& [key, output] = stack.back();
                const auto& node    = nodes.at(key);
                if (output > node.choices.size())
                {
                    path.erase(key);
                    stack.pop_back();
                    continue;
                }
                const auto index = output++;
                if (index == node.choices.size() && !node.canContinue())
                    continue;
                const auto& target = index < node.choices.size() ? node.choices[index].targetNode : node.nextNode;
                if (path.contains(target))
                    result.loops.emplace(key, index);
                else if (nodes.contains(target) && visited.insert(target).second)
                {
                    stack.emplace_back(target, 0);
                    path.insert(target);
                }
            }
        };
        visit(startNode);
        for (const auto& [key, node] : nodes)
            if (!visited.contains(key))
                result.unreachable.push_back(key);
        std::ranges::sort(result.unreachable);
        for (const auto& root : result.unreachable)
            visit(root);
        return result;
    }
} // namespace gts::dialogue
