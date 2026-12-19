#include "DialogueTypes.h"

namespace gts::dialogue
{
    const DialogueNode* DialogueGraph::findNode(const std::string& nodeId) const
    {
        const auto it = nodes.find(nodeId);
        return it == nodes.end() ? nullptr : &it->second;
    }
} // namespace gts::dialogue
