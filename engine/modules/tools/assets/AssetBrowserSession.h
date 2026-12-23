#pragma once
#include "AssetManifest.h"
#include "DirectoryListing.h"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
namespace gts::tools
{
    struct AssetBrowserEntry
    {
        std::string   manifestPath;
        std::string   resourcePath;
        std::string   displayName;
        bool          matches = true;
        assets::AssetManifest manifest;
        std::string   error;
        bool          valid = false;
        std::filesystem::file_time_type modified = std::filesystem::file_time_type::min();
        std::uintmax_t                  size     = 0;
    };
    class AssetBrowserSession
    {
        public:
        void                                  refresh(const std::vector<std::filesystem::path>& roots);
        const std::vector<AssetBrowserEntry>& assets() const;
        const AssetBrowserEntry*              selected() const;
        const std::string&                    filter() const;
        void                                  setFilter(std::string query);

        void select(const std::string& manifestPath);

        private:
        void                           clampSelection();
        void                           applyFilter();
        DirectoryListing               listing{".json"};
        std::vector<AssetBrowserEntry> entries;
        size_t                         selectedEntry = 0;
        std::string                    selectedPath;
        std::string                    search;
    };
} // namespace gts::tools
