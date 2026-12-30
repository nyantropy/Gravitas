#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "AssetManifest.h"
#include "ColliderShape.h"
#include "DebugDrawSettingsComponent.h"
#include "ToolCommand.h"
#include "ToolPropertyTypes.h"

namespace gts::tools
{
    class ColliderInspector
    {
        public:
        static ToolPropertySection describe(std::span<const physics::ColliderShape> shapes,
                                            uint32_t                                selection,
                                            ToolCommand                             select,
                                            ColliderSource                          source,
                                            const std::string&                      collisionNode,
                                            debugdraw::ColliderFilter               filter);
        static void                selectOption(ColliderChange& change, uint32_t value);
        static uint32_t            edit(std::vector<physics::ColliderShape>& shapes,
                                        uint32_t                             selection,
                                        const ColliderChange&                change,
                                        const assets::AssetManifestBounds*   bounds);
    };
} // namespace gts::tools
