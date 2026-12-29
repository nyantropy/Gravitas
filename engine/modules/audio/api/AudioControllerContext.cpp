#include "AudioControllerContext.h"
#include "EcsControllerContext.h"

namespace gts::audio
{
    const AudioControllerContext& controllerContext(const EcsControllerContext& ctx)
    {
        return ctx.frameData.get<AudioControllerContext>();
    }
} // namespace gts::audio
