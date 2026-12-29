#pragma once

struct EcsControllerContext;

namespace gts::audio
{
    class Audio;

    struct AudioControllerContext
    {
        Audio* audio = nullptr;
    };

    const AudioControllerContext& controllerContext(const EcsControllerContext& ctx);
} // namespace gts::audio
