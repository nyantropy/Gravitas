#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include "ToolPropertyTypes.h"
#include "VisualPrefab.h"

namespace gts::tools
{
    class PrefabInspector
    {
        public:
        void                             refreshEffects(const std::filesystem::path& directory);
        std::vector<ToolPropertySection> describe(const rendering::VisualPrefabPart&       part,
                                                  const rendering::VisualPrefabAttachment* attachment) const;
        rendering::VisualPrefabAttachment
        createAttachment(std::size_t option, std::string name, const rendering::VisualPrefabPart& part) const;
        static void editAttachment(rendering::VisualPrefabAttachment& attachment, const ToolCommand& command);
        static void editMaterial(rendering::VisualPrefabPart& part, const ToolCommand& command);

        private:
        std::vector<std::string>               effects;
        std::vector<gts::ui::UiDropdownOption> choices;
    };
} // namespace gts::tools
