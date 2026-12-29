#include "AudioRuntime.h"

#include <algorithm>
#include <array>
#include <iostream>
#include "AudioControllerContext.h"
#include "EcsControllerContext.h"

namespace gts::audio
{
    AudioRuntime::AudioRuntime(AudioConfig config) : audio(config)
    {
        if (!audio.outputStatus().error.empty())
            std::cerr << "Audio startup failed: " << audio.outputStatus().error << '\n';
    }

    const char* AudioRuntime::name() const
    {
        return "Audio";
    }

    void AudioRuntime::supply(EcsControllerContext& ctx)
    {
        ctx.frameData.edit<AudioControllerContext>().audio = &audio;
    }

    void AudioRuntime::advance(double elapsedSeconds)
    {
        if (!audio.outputStatus().error.empty())
            return;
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
