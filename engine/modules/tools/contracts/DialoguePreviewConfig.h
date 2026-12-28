#pragma once

#include <string>

class ECSWorld;

namespace gts::dialogue
{
    class DialogueRuntime;
    struct DialogueGraph;
} // namespace gts::dialogue

namespace gts::tools
{
    // Both operations receive only the preview's disposable world. No scene or frame services.
    struct DialoguePreviewConfig
    {
        void (*prepare)(ECSWorld&, dialogue::DialogueRuntime&) = nullptr;
        std::string (*describe)(const ECSWorld&)               = nullptr;
    };

    // Synchronous scene request. Clear the refusal only after accepting the playtest.
    struct DialoguePlaytestRequested
    {
        const dialogue::DialogueGraph& graph;
        std::string&                   refusal;
    };
} // namespace gts::tools
