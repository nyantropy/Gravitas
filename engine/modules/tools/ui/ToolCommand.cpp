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
        commands.push_back(std::move(command));
    }

    std::vector<ToolCommand> ToolCommandQueue::consume()
    {
        std::vector<ToolCommand> result = std::move(commands);
        commands.clear();
        return result;
    }
} // namespace gts::tools
