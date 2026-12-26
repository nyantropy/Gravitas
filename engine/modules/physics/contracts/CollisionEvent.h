#pragma once

#include "Entity.h"

struct CollisionEvent
{
    Entity a                 = Entity{0};
    Entity b                 = Entity{0};
    bool   hasSolidContact   = false;
    bool   hasTriggerContact = false;
};
