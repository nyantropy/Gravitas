#include "AssetBrowserSession.h"
#include "AssetManifestPaths.h"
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

    const std::vector<physics::ColliderShape>& AssetBrowserEntry::colliders() const
    {
        if (!colliderHistory.dirty())
            return manifest.colliders;
        if (const auto* applied = colliderHistory.pending(false))
            return applied->after;

        // Undoing back past the save point can leave every retained edit on the redo side.
        return colliderHistory.pending(true)->before;
    }

    uint32_t AssetBrowserEntry::applyColliderCommand(const ToolCommand& command, uint32_t selection)
    {
        if (!valid || !editable)
            return selection;

        switch (command.type)
        {
        case ToolCommandType::EditCollider:
        {
            const auto& before   = colliders();
            auto        after    = before;
            const auto  selected = ColliderInspector::edit(after, selection, command.collider, &manifest.bounds);
            if (before == after)
                return selection;
            if (selected && manifest.collisionNode.empty() &&
                std::holds_alternative<physics::TriangleMesh>(after.at(selected - 1).geometry))
                throw std::invalid_argument("Mesh colliders require a collision node");
            if (selected)
                after.at(selected - 1).validatePlacement(glm::scale(glm::mat4(1), manifest.scale));
            colliderHistory.record({before, std::move(after), selection, selected});
            colliderStatus = "Unsaved colliders  |  Save before adding this asset to World";
            return selected;
        }
        case ToolCommandType::Undo:
        case ToolCommandType::Redo:
        {
            const bool  redo = command.type == ToolCommandType::Redo;
            const auto* edit = colliderHistory.pending(redo);
            if (!edit)
                return selection;
            colliderHistory.advance(redo);
            colliderStatus = colliderHistory.dirty() ? "Unsaved colliders" : "Colliders match saved asset";
            return redo ? edit->selection : edit->previousSelection;
        }
        case ToolCommandType::SaveAssetColliders:
        {
            if (sourceMissing || !colliderHistory.dirty())
                return selection;
            manifest = assets::saveAssetColliders(manifestPath, colliders(), &manifest);
            displayName = manifest.displayName;
            colliderHistory.markSaved();
            colliderStatus = "Saved colliders. Rebuild to stage the manifest.";
            return selection;
        }
        case ToolCommandType::RevertAssetColliders:
            if (sourceMissing)
            {
                colliderHistory = {};
                valid           = false;
                return 0;
            }
            manifest        = assets::loadAssetManifestOrThrow(manifestPath);
            colliderHistory = {};
            colliderStatus  = "Reloaded colliders from disk";
            return 0;
        default:
            throw std::invalid_argument("Unknown asset collider command");
        }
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
                if (entry.colliderHistory.dirty() || entry.sourceMissing)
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
            if (entry.sourceMissing || entry.colliderHistory.dirty())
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
                entry.colliderHistory = {};
                entry.colliderStatus.clear();
            }
            entry.manifest    = std::move(loaded);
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
