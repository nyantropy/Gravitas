#include "ToolCommand.h"
#include "GtsPaths.h"
#include <algorithm>
#include <stdexcept>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "ToolWorkspace.h"

namespace gts::tools
{
    std::filesystem::path ResourceTarget::destination(const std::set<std::filesystem::path>& reserved) const
    {
        namespace fs = std::filesystem;
        if (name.find_first_not_of(" \t\n\r") == std::string::npos)
            throw std::invalid_argument("Enter a display name");
        const auto root    = fs::weakly_canonical(GtsPaths::getProjectRoot() / "resources");
        const auto ext     = source.extension().string();
        const bool model   = type == ResourceType::Model;
        const bool texture = type == ResourceType::Texture;
        if ((model || texture) && !fs::is_regular_file(source))
            throw std::invalid_argument("Select a source file");
        if (model && ext != ".glb")
            throw std::invalid_argument("Choose a self-contained .glb");
        if (texture && ext != ".png" && ext != ".jpg" && ext != ".jpeg")
            throw std::invalid_argument("Choose a PNG or JPEG");
        std::string stem = name;
        for (auto& c : stem)
            if (std::string_view("\\/:*?\"<>|. ").find(c) != std::string_view::npos ||
                static_cast<unsigned char>(c) < 32)
                c = '_';
        const auto suffix      = type == ResourceType::Folder || model ? "" : texture ? ext : ".json";
        auto       destination = root / folder / (stem + suffix);
        if (folder.empty() || folder.is_absolute() || folder.lexically_normal() != folder || *folder.begin() == ".." ||
            fs::weakly_canonical(destination) != destination)
            throw std::invalid_argument("Choose a project folder");
        if (model)
        {
            if (*folder.begin() != "assets" || folder == "assets")
                throw std::invalid_argument("Select a model category");
            for (auto parent = folder; !parent.empty(); parent = parent.parent_path())
                if (fs::exists(root / parent / "asset.json"))
                    throw std::invalid_argument("Models cannot be nested in another model");
        }
        else if (texture)
        {
            if (*folder.begin() != "textures")
                throw std::invalid_argument("Select a texture folder");
        }
        else if ((*folder.begin() != "prefabs" && *folder.begin() != "particles" && *folder.begin() != "materials" &&
                  *folder.begin() != "textures") ||
                 (type == ResourceType::Material && *folder.begin() != "materials" && *folder.begin() != "textures") ||
                 (type == ResourceType::Effect && *folder.begin() != "particles") ||
                 (type == ResourceType::Prefab && *folder.begin() != "prefabs"))
            throw std::invalid_argument("Choose a project folder for this resource");
        const auto occupied = [&]
        {
            if (reserved.contains(destination) || fs::exists(fs::symlink_status(destination)))
                return true;
            if (!texture)
                return false;
            for (const auto extension : {".png", ".jpg", ".jpeg"})
                if (fs::exists(fs::path(destination).replace_extension(extension)))
                    return true;
            return false;
        };
        for (int i = 2; occupied(); ++i)
            destination = root / folder / (stem + "_" + std::to_string(i) + suffix);
        return destination;
    }

    ToolCommand::ToolCommand(ToolCommandType inType) : type(inType) {}

    ToolCommand::ToolCommand(ToolCommandType inType, ToolWorkspace inWorkspace) : type(inType), workspace(inWorkspace)
    {
    }

    void ToolCommandQueue::push(ToolCommand command)
    {
        // A single dispatch can deliver several committed characters.
        const bool textChange = command.type == ToolCommandType::FilterAssets ||
                                command.type == ToolCommandType::FilterHierarchy ||
                                command.type == ToolCommandType::NameAttachment;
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
