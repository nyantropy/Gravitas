#include "UiControllerContext.h"

#include "EcsControllerContext.h"

namespace gts::ui
{
    const UiControllerContext& controllerContext(const EcsControllerContext& ctx)
    {
        return ctx.frameData.get<UiControllerContext>();
    }

    UiControllerContext& controllerContext(EcsControllerContext& ctx)
    {
        return ctx.frameData.edit<UiControllerContext>();
    }
} // namespace gts::ui
