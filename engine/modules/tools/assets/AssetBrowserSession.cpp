#include "AssetBrowserSession.h"
#include "AssetManifestPaths.h"
#include <algorithm>
#include "ToolStringUtils.h"
#include <iterator>
#include <set>
#include <system_error>
#include <unordered_map>
#include <utility>
namespace gts::tools
{
    namespace
    {
        std::string normalizedPathString(const std::filesystem::path& path)
        {
            return path.lexically_normal().generic_string();
        }
    } // namespace
    void AssetBrowserSession::refresh(const std::vector<std::filesystem::path>& roots)
    {
        namespace fs = std::filesystem;
        bool changed = listing.refresh(roots);
        if (changed)
        {
            std::vector<std::pair<fs::path, std::string>> manifestPaths;
            std::set<std::string>                         seen;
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
                if (seen.insert(key).second)
                    manifestPaths.emplace_back(std::move(path), key);
            }
            std::sort(manifestPaths.begin(), manifestPaths.end());

            std::unordered_map<std::string, AssetBrowserEntry> previous;
            for (auto& entry : entries)
                previous.emplace(entry.manifestPath, std::move(entry));
            entries.clear();
            entries.reserve(manifestPaths.size());
            for (auto& [path, resourcePath] : manifestPaths)
            {
                auto& entry        = entries.emplace_back();
                auto  manifestPath = path.generic_string();
                if (auto existing = previous.find(manifestPath); existing != previous.end())
                    entry = std::move(existing->second);
                else
                    entry.manifestPath = std::move(manifestPath);
                entry.resourcePath = std::move(resourcePath);
            }
        }

        for (auto& entry : entries)
        {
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
            entry.manifest    = {};
            entry.valid       = assets::loadAssetManifest(entry.manifestPath, entry.manifest, &entry.error);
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

    const AssetBrowserEntry* AssetBrowserSession::selected() const
    {
        if (entries.empty())
            return nullptr;
        if (entries[selectedEntry].matches)
            return &entries[selectedEntry];

        // Preview the first match without replacing the user's explicit selection.
        const auto first = std::ranges::find(entries, true, &AssetBrowserEntry::matches);
        return first == entries.end() ? nullptr : &*first;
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
