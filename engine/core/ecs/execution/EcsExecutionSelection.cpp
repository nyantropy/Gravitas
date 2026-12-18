#include "EcsExecutionSelection.h"

EcsExecutionSelection::EcsExecutionSelection(std::string id, EcsSystemMask mask)
    : id(std::move(id)), enabledSystems(mask)
{
}

bool EcsExecutionSelection::contains(EcsSystemGroup group) const
{
    return containsSystemGroup(enabledSystems, group);
}
