#include "RenderingControllerContext.h"

namespace gts::rendering
{
    const RenderingControllerContext& controllerContext(const EcsControllerContext& ctx)
    {
        return ctx.frameData.get<RenderingControllerContext>();
    }

    RenderingControllerContext& controllerContext(EcsControllerContext& ctx)
    {
        return ctx.frameData.edit<RenderingControllerContext>();
    }
} // namespace gts::rendering
