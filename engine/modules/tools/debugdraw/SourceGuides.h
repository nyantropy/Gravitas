#pragma once

#include "DebugDrawQueueComponent.h"
#include "DebugDrawSettingsComponent.h"
#include "Entity.h"

class ECSWorld;

namespace gts::tools
{
    void drawSourceGuides(const ECSWorld&                              world,
                          Entity                                       selected,
                          const debugdraw::DebugDrawSettingsComponent& settings,
                          debugdraw::DebugDrawQueueComponent&          queue);
} // namespace gts::tools
