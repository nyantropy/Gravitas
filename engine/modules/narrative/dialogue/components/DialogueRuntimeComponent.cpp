#include "DialogueRuntimeComponent.h"

namespace gts::dialogue
{
    void DialogueGraphRegistryComponent::addGraph(const DialogueGraph& graph)
    {
        if (!graph.id.empty())
            graphs[graph.id] = graph;
    }

    const DialogueGraph* DialogueGraphRegistryComponent::findGraph(const std::string& graphId) const
    {
        const auto it = graphs.find(graphId);
        return it == graphs.end() ? nullptr : &it->second;
    }

    bool DialogueStartRequestComponent::tryRequestGraphId(const std::string& inGraphId)
    {
        if (requested)
            return false;
        requestGraphId(inGraphId);
        return true;
    }

    void DialogueStartRequestComponent::requestGraphId(const std::string& inGraphId)
    {
        requested      = true;
        graphId        = inGraphId;
        graph          = DialogueGraph{};
        useInlineGraph = false;
    }

    void DialogueStartRequestComponent::requestGraph(const DialogueGraph& inGraph)
    {
        requested      = true;
        graphId        = inGraph.id;
        graph          = inGraph;
        useInlineGraph = true;
    }
} // namespace gts::dialogue
