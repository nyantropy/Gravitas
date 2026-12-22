#include "AssetBrowserSession.h"
#include "AssetManifestPaths.h"
#include <algorithm>
#include <cctype>
#include <iterator>
#include <set>
#include <system_error>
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
        std::vector<std::pair<std::filesystem::path, std::string>> manifestPaths;
        std::set<std::string>                                      seen;

        for (const auto& root : roots)
        {

            std::error_code ec;
            if (!std::filesystem::exists(root, ec) || !std::filesystem::is_directory(root, ec))
                continue;

            const std::filesystem::recursive_directory_iterator end;
            std::filesystem::recursive_directory_iterator       it(
                root, std::filesystem::directory_options::skip_permission_denied, ec);
            while (!ec && it != end)
            {
                const std::filesystem::directory_entry& entry = *it;
                if (entry.is_regular_file(ec) && entry.path().filename() == "asset.json")
                {
                    std::error_code       canonicalError;
                    std::filesystem::path path = std::filesystem::weakly_canonical(entry.path(), canonicalError);
                    if (canonicalError)
                        path = entry.path().lexically_normal();
                    const auto        relative = pathRelativeToResourceAssets(path);
                    const std::string key      = relative ? relative->generic_string() : normalizedPathString(path);
                    if (seen.insert(key).second)
                        manifestPaths.emplace_back(std::move(path), key);
                }
                it.increment(ec);
            }
        }

        std::sort(manifestPaths.begin(), manifestPaths.end());

        entries.clear();
        entries.reserve(manifestPaths.size());
        for (auto& [manifestPath, resourcePath] : manifestPaths)
        {
            AssetBrowserEntry entry;
            entry.manifestPath = manifestPath.generic_string();
            entry.resourcePath = std::move(resourcePath);
            entry.valid        = loadAssetManifest(entry.manifestPath, entry.manifest, &entry.error);
            entry.displayName  = entry.valid ? entry.manifest.displayName : "";
            if (entry.displayName.empty())
                entry.displayName = manifestPath.parent_path().filename().string();
            if (entry.displayName.empty())
                entry.displayName = manifestPath.filename().string();
            entries.push_back(std::move(entry));
        }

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
        const auto matches = [&](const std::string& value)
        {
            return std::search(value.begin(),
                               value.end(),
                               search.begin(),
                               search.end(),
                               [](unsigned char a, unsigned char b)
                               {
                                   return std::tolower(a) == std::tolower(b);
                               }) != value.end();
        };
        for (auto& entry : entries)
            entry.matches = search.empty() || matches(entry.displayName) || matches(entry.resourcePath) ||
                            (entry.valid && matches(entry.manifest.id));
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
