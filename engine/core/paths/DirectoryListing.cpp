#include "DirectoryListing.h"

#include <algorithm>
#include <system_error>
#include <utility>

namespace gts
{
    DirectoryListing::DirectoryListing(std::filesystem::path extension) : extension(std::move(extension)) {}

    bool DirectoryListing::refresh(const std::vector<std::filesystem::path>& roots)
    {
        namespace fs        = std::filesystem;
        const auto modified = [](const fs::path& path)
        {
            std::error_code error;
            // A missing root has file_time_type::min() until it appears.
            return fs::last_write_time(path, error);
        };
        const auto unchanged = [&](const Directory& directory)
        {
            return modified(directory.path) == directory.modified;
        };
        if (roots == scannedRoots && std::ranges::all_of(directories, unchanged))
            return false;

        scannedRoots = roots;
        directories.clear();
        paths.clear();
        for (const auto& root : roots)
        {
            directories.push_back({root, modified(root)});
            std::error_code error;
            if (!fs::is_directory(root, error))
                continue;

            fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, error);
            while (!error && it != fs::recursive_directory_iterator{})
            {
                const auto& path = it->path();
                if (it->is_directory(error))
                    directories.push_back({path, modified(path)});
                else if (path.extension() == extension && it->is_regular_file(error))
                    paths.push_back(path);
                it.increment(error);
            }
            if (error)
                scannedRoots.clear();
        }
        return true;
    }

    const std::vector<std::filesystem::path>& DirectoryListing::files() const
    {
        return paths;
    }
} // namespace gts
