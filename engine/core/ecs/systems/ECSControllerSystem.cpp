#include "ECSControllerSystem.h"

std::string_view ECSControllerSystem::getName() const
{
    return debugName;
}

void ECSControllerSystem::setDebugName(std::string_view name)
{
    debugName = name;
}
