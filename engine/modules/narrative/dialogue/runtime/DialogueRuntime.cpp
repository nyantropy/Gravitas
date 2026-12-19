#include "DialogueRuntime.h"

#include <cstddef>
#include <utility>

namespace gts::dialogue
{
    DialogueRuntime::DialogueRuntime() = default;

    DialogueRuntime::DialogueRuntime(DialogueRuntimeConfig inConfig) : config(inConfig) {}

    void DialogueRuntime::setConfig(const DialogueRuntimeConfig& inConfig)
    {
        config = inConfig;
    }

    const DialogueRuntimeConfig& DialogueRuntime::getConfig() const
    {
        return config;
    }

    DialogueConditionRegistry& DialogueRuntime::conditions()
    {
        return conditionRegistry;
    }

    const DialogueConditionRegistry& DialogueRuntime::conditions() const
    {
        return conditionRegistry;
    }

    DialogueActionRegistry& DialogueRuntime::actions()
    {
        return actionRegistry;
    }

    const DialogueActionRegistry& DialogueRuntime::actions() const
    {
        return actionRegistry;
    }

    bool DialogueRuntime::start(const DialogueGraph& graph, DialogueContext context)
    {
        DialogueGraph ownedGraph = graph;
        return start(std::move(ownedGraph), std::move(context));
    }

    bool DialogueRuntime::start(DialogueGraph&& graph, DialogueContext context)
    {
        activeGraph = std::move(graph);
        status      = DialogueRuntimeStatus::Active;
        currentNodeId.clear();
        visibleChoices.clear();
        revision++;

        context.graphId = activeGraph.id;
        return enterNode(activeGraph.startNode, context);
    }

    void DialogueRuntime::end(DialogueContext context)
    {
        if (!isActive())
            return;

        if (!ending)
        {
            ending          = true;
            context.graphId = activeGraph.id;
            context.nodeId  = currentNodeId;
            executeCurrentExitActions(context);
            ending = false;
        }
        currentNodeId.clear();
        visibleChoices.clear();
        status = DialogueRuntimeStatus::Ended;
        revision++;
    }

    bool DialogueRuntime::advance(DialogueContext context)
    {
        if (!isActive())
            return false;

        refreshVisibleChoices(context);
        if (!visibleChoices.empty())
            return false;

        const DialogueNode* node = getCurrentNode();
        if (node != nullptr && !node->nextNode.empty())
        {
            const std::string targetNode = node->nextNode;
            context.graphId              = activeGraph.id;
            context.nodeId               = currentNodeId;
            executeCurrentExitActions(context);
            return enterNode(targetNode, context);
        }

        end(context);
        return true;
    }

    bool DialogueRuntime::selectChoice(std::size_t visibleChoiceIndex, DialogueContext context)
    {
        if (!isActive())
            return false;

        refreshVisibleChoices(context);
        if (visibleChoiceIndex >= visibleChoices.size())
            return false;

        const DialogueVisibleChoice visibleChoice = visibleChoices[visibleChoiceIndex];
        const DialogueNode*         node          = getCurrentNode();
        if (node == nullptr || visibleChoice.sourceIndex >= node->choices.size())
        {
            if (config.endOnMissingNode)
                end(context);
            return false;
        }

        const DialogueChoice choice = node->choices[visibleChoice.sourceIndex];
        context.graphId             = activeGraph.id;
        context.nodeId              = currentNodeId;

        if (!executeActions(choice.actions, context))
            return false;

        executeCurrentExitActions(context);
        if (choice.targetNode.empty())
        {
            end(context);
            return true;
        }

        return enterNode(choice.targetNode, context);
    }

    void DialogueRuntime::refreshVisibleChoices(DialogueContext context)
    {
        visibleChoices.clear();

        const DialogueNode* node = getCurrentNode();
        if (node == nullptr)
            return;

        context.graphId = activeGraph.id;
        context.nodeId  = currentNodeId;

        for (std::size_t i = 0; i < node->choices.size(); ++i)
        {
            const DialogueChoice& choice  = node->choices[i];
            bool                  visible = true;
            for (const DialogueCondition& condition : choice.conditions)
            {
                if (!conditionRegistry.evaluate(condition, context))
                {
                    visible = false;
                    break;
                }
            }
            if (!visible)
                continue;

            visibleChoices.push_back(DialogueVisibleChoice{i, choice.text, choice.targetNode});
        }
    }

    bool DialogueRuntime::isActive() const
    {
        return status == DialogueRuntimeStatus::Active;
    }

    DialogueRuntimeStatus DialogueRuntime::getStatus() const
    {
        return status;
    }

    const DialogueGraph& DialogueRuntime::getGraph() const
    {
        return activeGraph;
    }

    const DialogueNode* DialogueRuntime::getCurrentNode() const
    {
        if (!isActive() || currentNodeId.empty())
            return nullptr;

        return activeGraph.findNode(currentNodeId);
    }

    const std::string& DialogueRuntime::getCurrentNodeId() const
    {
        return currentNodeId;
    }

    const std::vector<DialogueVisibleChoice>& DialogueRuntime::getVisibleChoices() const
    {
        return visibleChoices;
    }

    uint64_t DialogueRuntime::getRevision() const
    {
        return revision;
    }

    bool DialogueRuntime::enterNode(const std::string& nodeId, DialogueContext context)
    {
        const DialogueNode* node = activeGraph.findNode(nodeId);
        if (node == nullptr)
        {
            if (config.endOnMissingNode)
                end(context);
            return false;
        }

        currentNodeId   = nodeId;
        context.graphId = activeGraph.id;
        context.nodeId  = currentNodeId;

        if (!executeActions(node->onEnterActions, context))
            return false;

        if (node->end)
        {
            end(context);
            return true;
        }

        refreshVisibleChoices(context);
        revision++;
        return true;
    }

    void DialogueRuntime::executeCurrentExitActions(DialogueContext& context)
    {
        const DialogueNode* node = getCurrentNode();
        if (node == nullptr)
            return;

        context.graphId = activeGraph.id;
        context.nodeId  = currentNodeId;
        executeActions(node->onExitActions, context);
    }

    bool DialogueRuntime::executeActions(const std::vector<DialogueAction>& actionsToRun, DialogueContext& context)
    {
        for (const DialogueAction& action : actionsToRun)
        {
            if (context.actionRequested)
                context.actionRequested(action, context);

            const bool executed = actionRegistry.execute(action, context);
            if (executed)
                continue;

            if (config.unknownActionPolicy == DialogueUnknownActionPolicy::EndDialogue)
            {
                end(context);
                return false;
            }
        }

        return true;
    }
} // namespace gts::dialogue
