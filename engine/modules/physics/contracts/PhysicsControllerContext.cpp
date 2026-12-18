#include "PhysicsControllerContext.h"

#include "EcsControllerContext.h"

namespace gts::physics
{
    const PhysicsControllerContext& controllerContext(const EcsControllerContext& ctx)
    {
        return ctx.frameData.get<PhysicsControllerContext>();
    }

    PhysicsControllerContext& controllerContext(EcsControllerContext& ctx)
    {
        return ctx.frameData.edit<PhysicsControllerContext>();
    }
} // namespace gts::physics
