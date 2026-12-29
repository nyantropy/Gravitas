#include "AudioRuntime.h"

#include <algorithm>
#include <array>
#include <iostream>
#include "AudioControllerContext.h"
#include "EcsControllerContext.h"
#include "GtsScene.h"

namespace gts::audio
{
    // The installed module outlives the scene, including during load failure.
    struct AudioRuntime::ScenePlayback
    {
        Audio& owner;
        ~ScenePlayback()
        {
            owner.closeScene();
        }
    };

    AudioRuntime::AudioRuntime(AudioConfig config) : audio(config)
    {
        if (!audio.outputStatus().error.empty())
            std::cerr << "Audio startup failed: " << audio.outputStatus().error << '\n';
    }

    const char* AudioRuntime::name() const
    {
        return "Audio";
    }

    void AudioRuntime::supply(GtsScene& scene, EcsControllerContext& ctx)
    {
        audio.collectFinished();
        if (!scene.findSceneResource<ScenePlayback>())
            scene.createSceneResource<ScenePlayback>(audio);
        ctx.frameData.edit<AudioControllerContext>().audio = &audio;
    }

    void AudioRuntime::afterSceneLoad(GtsScene& scene, EcsControllerContext& ctx)
    {
        // A scene may have cleared its initial resources in onLoad.
        supply(scene, ctx);
    }

    void AudioRuntime::beforeSceneUnload(GtsScene&, EcsControllerContext& ctx)
    {
        ctx.frameData.edit<AudioControllerContext>().audio = nullptr;
        audio.closeScene();
    }

    void AudioRuntime::advance(double elapsedSeconds, bool suspended)
    {
        if (!audio.outputStatus().error.empty())
            return;
        audio.suspendScene(suspended);
        if (audio.outputStatus().output == Output::Device)
        {
            audio.update();
            if (!audio.outputStatus().error.empty())
                std::cerr << audio.outputStatus().error << '\n';
            return;
        }
        remainder += elapsedSeconds * 48000.0;
        std::array<float, 2048> buffer;
        std::string             error;
        while (remainder >= 1.0)
        {
            const auto frames = static_cast<std::size_t>(std::min(remainder, 1024.0));
            if (!audio.renderOffline(std::span(buffer).first(frames * 2), error))
            {
                std::cerr << "Offline mix failed: " << error << '\n';
                break;
            }
            remainder -= frames;
        }
    }
} // namespace gts::audio
