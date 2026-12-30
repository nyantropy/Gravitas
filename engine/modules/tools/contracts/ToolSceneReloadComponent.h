#pragma once

#include <functional>
#include <memory>

#include "GtsSceneTransitionData.h"

struct EcsControllerContext;

namespace gts::scene
{
    class CompositionLibrary;
}

namespace gts::tools
{
    // Installed by a host scene when restarting requires validated source data.
    struct ToolSceneReloadComponent
    {
        std::function<std::unique_ptr<GtsSceneTransitionData>(const EcsControllerContext&, scene::CompositionLibrary&)>
            prepare;
    };
} // namespace gts::tools
