#pragma once
#include "water/Water.h"
#include <optional>

namespace gts::tools
{
    struct ToolCommand;
    struct ToolPropertySection;
    struct WorkingPlanes;

    class WaterEditor
    {
        public:
        void describe(const scene::Water&               water,
                      const assets::AssetCatalog&       catalog,
                      std::vector<ToolPropertySection>& sections) const;
        bool configure(const ToolCommand& command);
        void edit(scene::Water& water, const assets::AssetCatalog& catalog, const ToolCommand& command) const;
        void cancel(ECSWorld& world, const assets::AssetCatalog& catalog);
        std::optional<scene::Water> gesture(ECSWorld&                   world,
                                            Entity                      entity,
                                            const scene::Water&         source,
                                            const assets::AssetCatalog& catalog,
                                            const WorkingPlanes&        planes);
        enum class Tool
        {
            Off,
            Paint,
            Erase,
            Draw,
            Move,
            Drop,
            Lip,
            Landing
        };
        Tool tool = Tool::Off;

        private:
        uint32_t                    point = 0, radius = 0;
        Entity                      owner = INVALID_ENTITY;
        std::optional<scene::Water> original, working;
        std::optional<glm::ivec2>   last;
        bool                        changed = false;
    };
} // namespace gts::tools
