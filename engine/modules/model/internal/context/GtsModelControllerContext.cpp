#include "GtsModelControllerContext.h"
#include "EcsControllerContext.h"

namespace gts::model
{
    const ModelControllerContext& controllerContext(const EcsControllerContext& ctx)
    {
        return ctx.frameData.get<ModelControllerContext>();
    }

    ModelControllerContext& controllerContext(EcsControllerContext& ctx)
    {
        return ctx.frameData.edit<ModelControllerContext>();
    }
} // namespace gts::model
