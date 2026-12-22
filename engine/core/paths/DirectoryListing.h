#pragma once

#include <filesystem>
#include <vector>

namespace gts
{
    class DirectoryListing
    {
        public:
        explicit DirectoryListing(std::filesystem::path extension);

        // Reports a new directory scan. File contents can change independently.
        bool                                      refresh(const std::vector<std::filesystem::path>& roots);
        const std::vector<std::filesystem::path>& files() const;

        private:
        struct Directory
        {
            std::filesystem::path           path;
            std::filesystem::file_time_type modified;
        };

        std::filesystem::path              extension;
        std::vector<std::filesystem::path> scannedRoots;
        std::vector<Directory>             directories;
        std::vector<std::filesystem::path> paths;
    };
} // namespace gts
