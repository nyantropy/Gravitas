#pragma once

#include <string>
#include <unordered_map>

#include "DialogueRuntime.h"

namespace gts::dialogue
{
    struct DialogueRuntimeComponent
    {
        DialogueRuntime runtime;
    };

    struct DialogueGraphRegistryComponent
    {
        void addGraph(const DialogueGraph& graph);

        const DialogueGraph* findGraph(const std::string& graphId) const;

        private:
        std::unordered_map<std::string, DialogueGraph> graphs;
    };

    struct DialogueStartRequestComponent
    {
        bool tryRequestGraphId(const std::string& inGraphId);
        void requestGraphId(const std::string& inGraphId);

        void requestGraph(const DialogueGraph& inGraph);

        private:
        friend class DialogueSystem;

        bool          requested = false;
        std::string   graphId;
        DialogueGraph graph;
        bool          useInlineGraph = false;
    };

    struct NPCInteractionComponent
    {
        std::string characterId;
        std::string dialogueGraphId;
    };
} // namespace gts::dialogue
