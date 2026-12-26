#include "ToolCommand.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "ToolWorkspace.h"

namespace gts::tools
{
    ToolCommand::ToolCommand(ToolCommandType inType) : type(inType) {}

    ToolCommand::ToolCommand(ToolCommandType inType, ToolWorkspace inWorkspace) : type(inType), workspace(inWorkspace)
    {
    }

    void ToolCommandQueue::push(ToolCommand command)
    {
        // A single dispatch can deliver several committed characters.
        const bool textChange =
            command.type == ToolCommandType::FilterAssets || command.type == ToolCommandType::FilterHierarchy ||
            command.type == ToolCommandType::NameAttachment || command.type == ToolCommandType::NameDocument;
        if (textChange && !commands.empty() && commands.back().type == command.type)
            commands.back() = std::move(command);
        else
            commands.push_back(std::move(command));
    }

    std::vector<ToolCommand> ToolCommandQueue::consume()
    {
        std::vector<ToolCommand> result = std::move(commands);
        commands.clear();
        return result;
    }
} // namespace gts::tools
