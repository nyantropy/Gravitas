#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include "AssetBrowserSession.h"
#include "DirectoryListing.h"
#include "ToolPropertyTypes.h"
#include "VisualPrefab.h"

namespace gts::tools
{
    class PrefabInspector
    {
        public:
        void                             refreshChoices(const std::filesystem::path& assetsRoot);
        std::vector<ToolPropertySection> describe(const rendering::VisualPrefabPart&       part,
                                                  const rendering::VisualPrefabAttachment* attachment) const;
        rendering::VisualPrefabAttachment
        createAttachment(std::size_t option, std::string name, const rendering::VisualPrefabPart& part) const;
        static void editAttachment(rendering::VisualPrefabAttachment& attachment, const ToolCommand& command);
        void        editPart(rendering::VisualPrefabPart& part, const ToolCommand& command) const;

        private:
        AssetBrowserSession                    browser;
        DirectoryListing                       particleFiles{".json"};
        std::vector<std::string>               effects;
        std::vector<gts::ui::UiDropdownOption> choices;
    };
} // namespace gts::tools
