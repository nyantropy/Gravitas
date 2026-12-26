#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include "AssetBrowserSession.h"
#include "DirectoryListing.h"
#include "ToolPropertyTypes.h"
#include "SceneComposition.h"

namespace gts::tools
{
    class PrefabInspector
    {
        public:
        void                             refreshChoices(const std::filesystem::path& assetsRoot);
        static bool                      canAttach(const scene::Node& node);
        std::vector<ToolPropertySection> describe(const scene::Node& node) const;
        scene::Node createAttachment(std::size_t option, std::string name, const scene::Node& parent) const;
        void        editSource(scene::NodeSource& source, const ToolCommand& command) const;

        private:
        AssetBrowserSession                    browser;
        DirectoryListing                       particleFiles{".json"};
        std::vector<std::string>               effects;
        std::vector<gts::ui::UiDropdownOption> choices;
    };
} // namespace gts::tools
