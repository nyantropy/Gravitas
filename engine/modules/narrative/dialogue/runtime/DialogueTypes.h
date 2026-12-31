#pragma once

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace gts::dialogue
{
    struct DialogueAction
    {
        std::string                                  id;
        std::unordered_map<std::string, std::string> args;

        bool operator==(const DialogueAction&) const = default;
    };

    struct DialogueCondition
    {
        std::string                                  id;
        std::unordered_map<std::string, std::string> args;

        bool operator==(const DialogueCondition&) const = default;
    };

    struct DialogueChoice
    {
        std::string                    text;
        std::string                    targetNode;
        std::vector<DialogueCondition> conditions;
        std::vector<DialogueAction>    actions;

        bool operator==(const DialogueChoice&) const = default;
    };

    struct DialogueNode
    {
        std::string                 id;
        std::string                 speaker;
        std::string                 text;
        std::string                 nextNode;
        std::vector<DialogueChoice> choices;
        std::vector<DialogueAction> onEnterActions;
        std::vector<DialogueAction> onExitActions;
        bool                        end = false;

        bool canContinue() const;

        enum class ExternalLinks
        {
            Keep,
            Disconnect
        };
        void remapTargets(const std::map<std::string, std::string>& ids, ExternalLinks external = ExternalLinks::Keep);
        bool operator==(const DialogueNode&) const = default;
    };

    enum class DialogueReadMode
    {
        Playback,
        Editing
    };

    struct DialogueIssue
    {
        std::string nodeId;
        std::string message;
        bool        warning = false;
    };

    struct DialogueTopology
    {
        std::set<std::pair<std::string, std::size_t>> loops;
        std::vector<std::string>                      unreachable;
    };

    struct DialogueGraph
    {
        std::string                                   assetId;
        std::string                                   id;
        std::string                                   startNode;
        std::unordered_map<std::string, DialogueNode> nodes;

        const DialogueNode*        findNode(const std::string& nodeId) const;
        DialogueTopology           topology() const;
        std::vector<DialogueIssue> linkIssues() const;

        bool operator==(const DialogueGraph&) const = default;
    };

    struct DialogueVisibleChoice
    {
        std::size_t sourceIndex = 0;
        std::string text;
        std::string targetNode;
    };

    enum class DialogueUnknownActionPolicy
    {
        Ignore = 0,
        EndDialogue
    };

    struct DialogueRuntimeConfig
    {
        DialogueUnknownActionPolicy unknownActionPolicy = DialogueUnknownActionPolicy::Ignore;
        bool                        endOnMissingNode    = true;
    };
} // namespace gts::dialogue
