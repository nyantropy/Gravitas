#pragma once

#include "Audio.h"
#include "IEngineModule.h"

namespace gts::audio
{
    class AudioRuntime final : public IEngineModule
    {
        public:
        explicit AudioRuntime(AudioConfig config);
        const char* name() const override;
        void        supply(EcsControllerContext& ctx);
        void        advance(double elapsedSeconds);

        private:
        Audio  audio;
        double remainder = 0;
    };
} // namespace gts::audio
