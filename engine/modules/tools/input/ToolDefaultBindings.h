#pragma once

#include "InputBindingRegistry.h"
#include "GtsKey.h"

namespace gts::input::defaults::tools
{
    inline constexpr const char* NavigationContext = "engine.tools.navigation";
    void install(InputBindingRegistry& registry);
}
