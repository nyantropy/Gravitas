#pragma once

struct EcsControllerContext;

class IGtsPhysicsModule;

namespace gts::physics
{
    struct PhysicsControllerContext
    {
        // Optional borrow for the current controller call; never retain or adopt it.
        IGtsPhysicsModule* physics = nullptr;
    };

    const PhysicsControllerContext& controllerContext(const EcsControllerContext& ctx);

    PhysicsControllerContext& controllerContext(EcsControllerContext& ctx);
} // namespace gts::physics
