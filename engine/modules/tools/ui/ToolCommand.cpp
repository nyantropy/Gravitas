#include "ToolCommand.h"
#include "GtsPaths.h"
#include "SceneComposition.h"
#include <stdexcept>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "ToolWorkspace.h"

namespace gts::tools
{
    std::filesystem::path ResourceTarget::destination() const
    {
        namespace fs = std::filesystem;
        if (!scene::validCompositionName(id) || name.find_first_not_of(" \t\n\r") == std::string::npos)
            throw std::invalid_argument("Enter a name and a valid ID (letters, digits, - or _)");
        const auto root        = fs::weakly_canonical(GtsPaths::getProjectRoot() / "resources");
        const auto destination = root / folder / (type == ResourceType::Folder ? id : id + ".json");
        if (folder.empty() || folder.is_absolute() || folder.lexically_normal() != folder || *folder.begin() == ".." ||
            fs::weakly_canonical(destination) != destination ||
            (*folder.begin() != "prefabs" && *folder.begin() != "scenes" && *folder.begin() != "particles" &&
             *folder.begin() != "materials") ||
            (type == ResourceType::Material && *folder.begin() != "materials") ||
            (type == ResourceType::Effect && *folder.begin() != "particles") ||
            (type == ResourceType::Prefab && *folder.begin() != "prefabs") ||
            (type == ResourceType::Scene && *folder.begin() != "scenes"))
            throw std::invalid_argument("Choose a project folder for this resource");
        if (fs::exists(fs::symlink_status(destination)))
            throw std::runtime_error("Already exists: " + destination.lexically_relative(root).generic_string());
        return destination;
    }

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
