#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include "AssetBrowserSession.h"
#include "DirectoryListing.h"
#include "SceneComposition.h"
#include "ToolCommand.h"
#include "ToolPropertyTypes.h"
#include "UiDropdownWidget.h"

namespace gts::tools
{
    class NodeInspector
    {
        public:
        void refreshChoices(const std::filesystem::path& assetsRoot);
        void describe(const scene::Node&                node,
                      bool                              canAttach,
                      const scene::TerrainBrush&        brush,
                      std::vector<ToolPropertySection>& sections,
                      std::string&                      collisionNode) const;
        static void
        describeTransform(const TransformComponent& local, std::vector<ToolPropertySection>& sections, bool editable);
        void        additions(std::vector<gts::ui::UiDropdownOption>& options) const;
        scene::Node createAttachment(std::size_t option) const;
        void        editSource(scene::NodeSource& source, const ToolCommand& command) const;

        private:
        AssetBrowserSession                    browser;
        DirectoryListing                       particleFiles{".json"};
        std::vector<std::string>               effects;
        std::vector<gts::ui::UiDropdownOption> choices;
    };
} // namespace gts::tools
