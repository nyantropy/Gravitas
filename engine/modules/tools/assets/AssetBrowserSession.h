#pragma once
#include "AssetManifest.h"
#include "DirectoryListing.h"
#include "ColliderShape.h"
#include "EditHistory.h"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
namespace gts::tools
{
    struct ToolCommand;

    struct AssetBrowserEntry
    {
        struct ColliderEdit
        {
            std::vector<physics::ColliderShape> before;
            std::vector<physics::ColliderShape> after;
            uint32_t                            previousSelection = 0;
            uint32_t                            selection         = 0;
        };
        EditHistory<ColliderEdit> colliderHistory;
        bool                      editable = false;
        bool                      sourceMissing = false;
        std::string               colliderStatus;

        const std::vector<physics::ColliderShape>& colliders() const;
        uint32_t                                   applyColliderCommand(const ToolCommand& command, uint32_t selection);

        std::string                     manifestPath;
        std::string                     resourcePath;
        std::string                     displayName;
        bool                            matches = true;
        assets::AssetManifest           manifest;
        std::string                     error;
        bool                            valid    = false;
        std::filesystem::file_time_type modified = std::filesystem::file_time_type::min();
        std::uintmax_t                  size     = 0;
    };
    class AssetBrowserSession
    {
        public:
        void                                  refresh(const std::vector<std::filesystem::path>& roots);
        const std::vector<AssetBrowserEntry>& assets() const;
        const AssetBrowserEntry*              selected() const;
        AssetBrowserEntry*                    selected();
        const std::string&                    filter() const;
        void                                  setFilter(std::string query);

        void select(const std::string& manifestPath);

        private:
        std::size_t                    displayedIndex() const;
        void                           clampSelection();
        void                           applyFilter();
        DirectoryListing               listing{".json"};
        std::vector<AssetBrowserEntry> entries;
        size_t                         selectedEntry = 0;
        std::string                    selectedPath;
        std::string                    search;
    };
} // namespace gts::tools
