#pragma once
#include "AssetManifest.h"
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>
namespace gts::tools
{
    struct AssetBrowserEntry
    {
        std::string   manifestPath;
        AssetManifest manifest;
        std::string   error;
        bool          valid = false;
    };
    class AssetBrowserSession
    {
        public:
        void                                  refresh(const std::vector<std::filesystem::path>& roots);
        const std::vector<AssetBrowserEntry>& assets() const;
        const AssetBrowserEntry*              selected() const;
        size_t                                selectedIndex() const;
        const std::string&                    selectedManifestPath() const;
        void                                  select(const std::string& manifestPath);

        private:
        void                           clampSelection();
        std::vector<AssetBrowserEntry> entries;
        size_t                         selectedEntry = 0;
        std::string                    selectedPath;
    };
} // namespace gts::tools
