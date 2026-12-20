#include "AssetBrowserSession.h"
#include "AssetManifestPaths.h"
#include <algorithm>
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
        std::vector<std::filesystem::path> manifestPaths;
        std::set<std::string>              seen;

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
                        manifestPaths.push_back(path);
                }
                it.increment(ec);
            }
        }

        std::sort(manifestPaths.begin(), manifestPaths.end());

        entries.clear();
        entries.reserve(manifestPaths.size());
        for (const std::filesystem::path& manifestPath : manifestPaths)
        {
            AssetBrowserEntry entry;
            entry.manifestPath = manifestPath.generic_string();
            entry.valid        = loadAssetManifest(entry.manifestPath, entry.manifest, &entry.error);
            entries.push_back(std::move(entry));
        }

        clampSelection();
    }

    const std::vector<AssetBrowserEntry>& AssetBrowserSession::assets() const
    {
        return entries;
    }

    const AssetBrowserEntry* AssetBrowserSession::selected() const
    {
        if (entries.empty() || selectedEntry >= entries.size())
            return nullptr;
        return &entries[selectedEntry];
    }

    size_t AssetBrowserSession::selectedIndex() const
    {
        return selectedEntry;
    }

    const std::string& AssetBrowserSession::selectedManifestPath() const
    {
        return selectedPath;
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
            selectedEntry = 0;
            selectedPath.clear();
            return;
        }

        if (!selectedPath.empty())
        {
            const auto it = std::find_if(entries.begin(),
                                         entries.end(),
                                         [&](const AssetBrowserEntry& entry)
                                         {
                                             const std::string actualPath    = normalizedPathString(entry.manifestPath);
                                             const std::string requestedPath = normalizedPathString(selectedPath);
                                             if (actualPath == requestedPath)
                                                 return true;
                                             if (actualPath.size() <= requestedPath.size())
                                                 return false;

                                             const size_t offset = actualPath.size() - requestedPath.size();
                                             if (actualPath.compare(offset, requestedPath.size(), requestedPath) != 0)
                                                 return false;

                                             const char separator = actualPath[offset - 1u];
                                             return separator == '/' || separator == '\\';
                                         });
            if (it != entries.end())
            {
                selectedEntry = static_cast<size_t>(std::distance(entries.begin(), it));
                return;
            }
        }

        selectedEntry = std::min(selectedEntry, entries.size() - 1u);
        selectedPath  = entries[selectedEntry].manifestPath;
    }
} // namespace gts::tools
