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
        void        supply(GtsScene& scene, EcsControllerContext& ctx);
        void        afterSceneLoad(GtsScene& scene, EcsControllerContext& ctx) override;
        void        beforeSceneUnload(GtsScene& scene, EcsControllerContext& ctx) override;
        void        advance(double elapsedSeconds, bool suspended);

        private:
        struct ScenePlayback;
        Audio  audio;
        double remainder = 0;
    };
} // namespace gts::audio
