#include "ECSSimulationSystem.h"

std::string_view ECSSimulationSystem::getName() const
{
    return debugName;
}

void ECSSimulationSystem::setDebugName(std::string_view name)
{
    debugName = name;
}
