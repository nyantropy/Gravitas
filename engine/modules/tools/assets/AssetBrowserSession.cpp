#include "AssetBrowserSession.h"
#include "AssetManifestPaths.h"
#include "RuntimeAssetPolicy.h"
#include "ColliderInspector.h"
#include "GlmConfig.h"
#include "GtsPaths.h"
#include "ToolCommand.h"
#include "ToolStringUtils.h"
#include <algorithm>
#include <iterator>
#include <map>
#include <stdexcept>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <variant>
namespace gts::tools
{
    namespace
    {
        std::string normalizedPathString(const std::filesystem::path& path)
        {
            return path.lexically_normal().generic_string();
        }
    } // namespace

    bool AssetBrowserEntry::canPlace() const
    {
        return valid && !sourceMissing && !history.dirty();
    }

    const AssetBrowserEntry::Draft* AssetBrowserEntry::draft() const
    {
        if (!history.dirty())
            return nullptr;
        if (const auto* applied = history.pending(false))
            return &applied->after;

        // Undoing back past the save point can leave every retained edit on the redo side.
        return &history.pending(true)->before;
    }

    const std::vector<physics::ColliderShape>& AssetBrowserEntry::colliders() const
    {
        const auto* current = draft();
        return current ? current->colliders : manifest.colliders;
    }

    const assets::AssetAppearances& AssetBrowserEntry::appearances() const
    {
        const auto* current = draft();
        return current ? current->appearances : manifest.appearances;
    }

    const assets::Appearance& AssetBrowserEntry::selectedAppearance() const
    {
        const auto& choices = appearances();
        return variant ? choices.variants.at(variant - 1) : choices.defaults;
    }

    uint32_t AssetBrowserEntry::applyCommand(const ToolCommand&                      command,
                                             uint32_t                                selection,
                                             std::span<const assets::AppearancePart> parts)
    {
        if (!valid)
            return selection;
        const auto source = command.uintValue
                                ? std::optional(static_cast<assets::MaterialColorSource>(command.uintValue - 1))
                                : std::nullopt;
        if (command.type == ToolCommandType::PreviewColor)
        {
            preview = source;
            return selection;
        }
        if (command.type == ToolCommandType::SelectAppearance)
        {
            if (command.uintValue <= appearances().variants.size())
                variant = command.uintValue;
            return selection;
        }
        if (command.type == ToolCommandType::SelectMaterial)
        {
            if (command.uintValue < parts.size())
                material = command.uintValue;
            return selection;
        }
        if (!editable)
            return selection;
        switch (command.type)
        {
        case ToolCommandType::Undo:
        case ToolCommandType::Redo:
        {
            const bool  redo = command.type == ToolCommandType::Redo;
            const auto* edit = history.pending(redo);
            if (!edit)
                return selection;
            history.advance(redo);
            variant    = redo ? edit->variant : edit->previousVariant;
            editStatus = history.dirty() ? "Unsaved asset changes" : "Asset matches disk";
            return redo ? edit->selection : edit->previousSelection;
        }
        case ToolCommandType::SaveAsset:
            if (sourceMissing || !history.dirty())
                return selection;
            manifest    = assets::saveAssetEdits(manifestPath, colliders(), appearances(), parts, manifest);
            displayName = manifest.displayName;
            history.markSaved();
            editStatus = "Saved asset. Rebuild to stage the manifest.";
            return selection;
        case ToolCommandType::RevertAsset:
            if (sourceMissing)
                valid = false;
            else
                manifest = assets::loadAssetManifestOrThrow(manifestPath);
            history = {};
            variant = material = 0;
            preview.reset();
            editStatus = "Reloaded asset from disk";
            return 0;
        default:
            break;
        }

        Draft before{colliders(), appearances()};
        auto  after       = before;
        auto& choices     = after.appearances;
        auto& current     = variant ? choices.variants.at(variant - 1) : choices.defaults;
        auto  selected    = selection;
        auto  nextVariant = variant;
        switch (command.type)
        {
        case ToolCommandType::EditCollider:
            selected = ColliderInspector::edit(after.colliders, selection, command.collider, &manifest.bounds);
            if (selected && manifest.collisionNode.empty() &&
                std::holds_alternative<physics::TriangleMesh>(after.colliders.at(selected - 1).geometry))
                throw std::invalid_argument("Mesh colliders require a collision node");
            if (selected)
                after.colliders.at(selected - 1).validatePlacement(glm::scale(glm::mat4(1), manifest.scale));
            break;
        case ToolCommandType::NewAppearance:
        case ToolCommandType::RenameAppearance:
        case ToolCommandType::DuplicateAppearance:
        {
            if (command.value.find_first_not_of(" \t\r\n") == std::string::npos ||
                std::ranges::find(choices.variants, command.value, &assets::Appearance::name) != choices.variants.end())
                throw std::invalid_argument("Choose a unique, nonempty appearance name");
            if (command.type == ToolCommandType::RenameAppearance)
            {
                if (variant)
                    current.name = command.value;
                break;
            }
            auto added = command.type == ToolCommandType::DuplicateAppearance ? current : assets::Appearance{};
            added.name = command.value;
            choices.variants.push_back(std::move(added));
            nextVariant = static_cast<uint32_t>(choices.variants.size());
            break;
        }
        case ToolCommandType::DeleteAppearance:
            if (variant)
                choices.variants.erase(choices.variants.begin() + variant - 1);
            nextVariant = 0;
            break;
        case ToolCommandType::SetAppearanceColor:
            current.colorSource = source;
            break;
        case ToolCommandType::SetMaterialColor:
        {
            if (material >= parts.size())
                return selection;
            const auto& name = parts[material].material;
            std::erase_if(current.materials,
                          [&](const auto& entry)
                          {
                              return entry.material == name;
                          });
            if (source)
                current.materials.push_back({name, *source});
            break;
        }
        case ToolCommandType::ResetVisibility:
            current.parts.clear();
            break;
        case ToolCommandType::SetPartVisible:
        case ToolCommandType::SetMaterialVisible:
            if (command.index >= parts.size())
                return selection;
            {
                const auto& target = parts[command.index];
                const auto  inherited =
                    variant ? assets::resolveAppearance(parts, choices) : std::vector<assets::PartStyle>{};
                for (size_t i = 0; i < parts.size(); ++i)
                {
                    const auto& part = parts[i];
                    if (part.material != target.material ||
                        (command.type == ToolCommandType::SetPartVisible && part.node != target.node))
                        continue;
                    std::erase_if(current.parts,
                                  [&](const auto& entry)
                                  {
                                      return entry.node == part.node && entry.material == part.material;
                                  });
                    if (command.boolValue != (!variant || inherited[i].visible))
                        current.parts.push_back({part.node, part.material, command.boolValue});
                }
            }
            break;
        default:
            throw std::invalid_argument("Unknown asset command");
        }
        if (before == after)
            return selection;
        if (before.appearances != after.appearances)
            assets::validateAppearances(parts, choices);
        history.record({std::move(before), std::move(after), variant, nextVariant, selection, selected});
        variant    = nextVariant;
        editStatus = "Unsaved asset changes  |  Save before adding this asset to World";
        return selected;
    }

    void AssetBrowserSession::refresh(const std::vector<std::filesystem::path>& roots)
    {
        namespace fs = std::filesystem;
        bool changed = listing.refresh(roots);
        // Discarding an orphan also releases its row to a staged copy on the next refresh.
        if (changed || std::ranges::any_of(entries, [](const auto& entry) { return entry.sourceMissing && !entry.valid; }))
        {
            changed = true;
            std::map<std::string, fs::path> manifestPaths;
            for (const auto& file : listing.files())
            {
                if (file.filename() != "asset.json")
                    continue;
                std::error_code error;
                auto            path = fs::weakly_canonical(file, error);
                if (error)
                    path = file.lexically_normal();
                const auto        relative = assets::pathRelativeToResourceAssets(path);
                const std::string key      = relative ? relative->generic_string() : normalizedPathString(path);
                manifestPaths.try_emplace(key, std::move(path));
            }

            std::unordered_map<std::string, AssetBrowserEntry> previous;
            for (auto& entry : entries)
            {
                if (entry.sourceMissing && !entry.valid)
                    continue;
                // A staged copy must never take ownership of an edited project manifest.
                if (entry.history.dirty() || entry.sourceMissing)
                {
                    auto& path          = manifestPaths[entry.resourcePath];
                    entry.sourceMissing = path != entry.manifestPath;
                    path                = entry.manifestPath;
                }
                previous.emplace(entry.manifestPath, std::move(entry));
            }
            entries.clear();
            entries.reserve(manifestPaths.size());
            const auto projectAssets = fs::weakly_canonical(GtsPaths::getProjectRoot() / "resources/assets");
            for (const auto& [resourcePath, path] : manifestPaths)
            {
                auto& entry        = entries.emplace_back();
                auto  manifestPath = path.generic_string();
                if (auto existing = previous.find(manifestPath); existing != previous.end())
                    entry = std::move(existing->second);
                else
                    entry.manifestPath = std::move(manifestPath);
                entry.editable     = !fs::path(resourcePath).is_absolute() && path == projectAssets / resourcePath;
                entry.resourcePath = resourcePath;
            }
            std::ranges::sort(entries, {}, &AssetBrowserEntry::manifestPath);
        }

        for (auto& entry : entries)
        {
            // A dirty entry keeps its saved baseline until Save or Revert resolves external changes.
            if (entry.sourceMissing || entry.history.dirty())
                continue;
            const fs::path  path(entry.manifestPath);
            std::error_code error;
            const auto      modified = fs::last_write_time(path, error);
            const auto      size     = error ? 0 : fs::file_size(path, error);
            if (!error && modified == entry.modified && size == entry.size)
                continue;

            changed        = true;
            entry.modified = modified;
            entry.size     = size;
            entry.error.clear();
            assets::AssetManifest loaded;
            entry.valid = assets::loadAssetManifest(entry.manifestPath, loaded, &entry.error);
            if (!entry.valid || entry.manifest != loaded)
            {
                entry.history = {};
                entry.variant = entry.material = 0;
                entry.preview.reset();
                entry.editStatus.clear();
            }
            entry.manifest    = std::move(loaded);
            const auto thumbnail =
                assets::expectedCookedThumbnailPath(fs::path("resources/assets") / entry.manifest.sourceModelPath);
            entry.thumbnail   = entry.valid && fs::is_regular_file(thumbnail, error) ? thumbnail.generic_string() : "";
            entry.displayName = entry.valid ? entry.manifest.displayName : "";
            if (entry.displayName.empty())
                entry.displayName = path.parent_path().filename().string();
            if (entry.displayName.empty())
                entry.displayName = path.filename().string();
        }

        if (!changed)
            return;
        clampSelection();
        if (!search.empty())
            applyFilter();
    }

    const std::vector<AssetBrowserEntry>& AssetBrowserSession::assets() const
    {
        return entries;
    }

    std::size_t AssetBrowserSession::displayedIndex() const
    {
        if (!entries.empty() && entries[selectedEntry].matches)
            return selectedEntry;

        // Preview the first match without replacing the user's explicit selection.
        const auto first = std::ranges::find(entries, true, &AssetBrowserEntry::matches);
        return static_cast<std::size_t>(first - entries.begin());
    }

    const AssetBrowserEntry* AssetBrowserSession::selected() const
    {
        const auto index = displayedIndex();
        return index == entries.size() ? nullptr : &entries[index];
    }

    AssetBrowserEntry* AssetBrowserSession::selected()
    {
        const auto index = displayedIndex();
        return index == entries.size() ? nullptr : &entries[index];
    }

    const std::string& AssetBrowserSession::filter() const
    {
        return search;
    }

    void AssetBrowserSession::setFilter(std::string query)
    {
        search = std::move(query);
        applyFilter();
    }

    void AssetBrowserSession::applyFilter()
    {
        for (auto& entry : entries)
            entry.matches = toolui::matchesSearch(entry.displayName, search) ||
                            toolui::matchesSearch(entry.resourcePath, search) ||
                            (entry.valid && toolui::matchesSearch(entry.manifest.id, search));
    }

    void AssetBrowserSession::select(const std::string& manifestPath)
    {
        selectedPath = normalizedPathString(manifestPath);
        clampSelection();
    }

    void AssetBrowserSession::clampSelection()
    {
        if (entries.empty())
        {
            // Preserve a launch preset until the first scan finds manifests.
            selectedEntry = 0;
            return;
        }

        if (!selectedPath.empty())
        {
            const auto it = std::find_if(entries.begin(),
                                         entries.end(),
                                         [&](const AssetBrowserEntry& entry)
                                         {
                                             const auto& path = entry.manifestPath;
                                             if (path == selectedPath)
                                                 return true;
                                             if (!path.ends_with(selectedPath))
                                                 return false;
                                             const char separator = path[path.size() - selectedPath.size() - 1u];
                                             return separator == '/' || separator == '\\';
                                         });
            if (it != entries.end())
            {
                selectedEntry = static_cast<size_t>(std::distance(entries.begin(), it));
                selectedPath  = it->manifestPath;
                return;
            }
        }

        selectedEntry = std::min(selectedEntry, entries.size() - 1u);
        selectedPath  = entries[selectedEntry].manifestPath;
    }
} // namespace gts::tools
