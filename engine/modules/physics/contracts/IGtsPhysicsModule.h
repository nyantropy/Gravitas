#pragma once

#include <vector>

struct CollisionEvent;

class IGtsPhysicsModule
{
    public:
    virtual ~IGtsPhysicsModule();

    virtual const std::vector<CollisionEvent>& getCollisions() const = 0;
};
