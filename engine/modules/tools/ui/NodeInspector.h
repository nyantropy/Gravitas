#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "AssetBrowserSession.h"

#include "SceneComposition.h"
#include "WaterEditor.h"
#include "ToolCommand.h"
#include "ToolPropertyTypes.h"
#include "UiDropdownWidget.h"

namespace gts::tools
{
    class NodeInspector
    {
        public:
        WaterEditor waterEditor;
        static constexpr uint32_t PointLightOption   = 1;
        static constexpr uint32_t CreateEffectOption = 2;
        void                      refreshChoices(std::shared_ptr<const ProjectIndex> index);
        void                      describe(const scene::Node&                node,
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
        std::shared_ptr<const ProjectIndex>    project;
        std::vector<gts::ui::UiDropdownOption> choices;
    };
} // namespace gts::tools
