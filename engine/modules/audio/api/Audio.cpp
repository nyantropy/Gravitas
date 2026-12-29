#include "Audio.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>
#include <miniaudio.h>

namespace gts::audio
{
    namespace
    {
        struct SoundDeleter
        {
            void operator()(ma_sound* sound) const
            {
                ma_sound_uninit(sound);
                delete sound;
            }
        };

        using Sound = std::unique_ptr<ma_sound, SoundDeleter>;

        struct ActiveVoice
        {
            Sound                     sound;
            std::shared_ptr<Playback> result;
        };
    } // namespace

    class Clip
    {
        public:
        Sound     source;
        ma_uint32 channels = 0;
    };

    struct Audio::Impl
    {
        ma_engine                        engine{};
        std::vector<std::weak_ptr<Clip>> clips;
        std::vector<ActiveVoice>         voices;

        Impl();
        ~Impl()
        {
            for (const auto& voice : voices)
                voice.result->state = PlaybackState::Stopped;
            voices.clear();
            // Resource handles can outlive the resource manager that owns their PCM.
            for (const auto& weak : clips)
                if (const auto clip = weak.lock())
                    clip->source.reset();
            ma_engine_uninit(&engine);
        }
    };

    Audio::Impl::Impl()
    {
        auto config       = ma_engine_config_init();
        config.noDevice   = MA_TRUE;
        config.channels   = 2;
        config.sampleRate = 48000;
        const auto result = ma_engine_init(&config, &engine);
        if (result != MA_SUCCESS)
            throw std::runtime_error(ma_result_description(result));
    }

    Audio::Audio() : impl(std::make_unique<Impl>()) {}

    Audio::~Audio() = default;

    ClipHandle Audio::loadClip(const std::filesystem::path& path, std::string& error)
    {
        error.clear();
        auto source = std::make_unique<ma_sound>();
        auto config = ma_sound_config_init_2(&impl->engine);
#ifdef _WIN32
        config.pFilePathW = path.c_str();
#else
        config.pFilePath = path.c_str();
#endif
        config.flags = MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_DEFAULT_ATTACHMENT;
        auto result  = ma_sound_init_ex(&impl->engine, &config, source.get());
        if (result != MA_SUCCESS)
        {
            error = path.string() + ": " + ma_result_description(result);
            return {};
        }

        Sound initialized(source.release());
        auto  clip   = std::make_shared<Clip>();
        clip->source = std::move(initialized);
        result       = ma_sound_get_data_format(clip->source.get(), nullptr, &clip->channels, nullptr, nullptr, 0);
        if (result != MA_SUCCESS || (clip->channels != 1 && clip->channels != 2))
        {
            error = path.string() + ": expected mono or stereo audio";
            return {};
        }
        std::erase_if(impl->clips,
                      [](const auto& weak)
                      {
                          return weak.expired();
                      });
        impl->clips.emplace_back(clip);
        return clip;
    }

    Voice Audio::play(const ClipHandle& clip, const PlayOptions& options, std::string& error)
    {
        error.clear();
        if (!clip || !clip->source || ma_sound_get_engine(clip->source.get()) != &impl->engine)
        {
            error = "Clip does not belong to this audio runtime";
            return {};
        }
        if (!std::isfinite(options.gain) || options.gain < 0)
        {
            error = "Invalid voice gain";
            return {};
        }

        auto       sound  = std::make_unique<ma_sound>();
        const auto result = ma_sound_init_copy(
            &impl->engine, clip->source.get(), MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, sound.get());
        if (result != MA_SUCCESS)
        {
            error = ma_result_description(result);
            return {};
        }
        ma_sound_set_looping(sound.get(), options.loop);
        ma_sound_set_volume(sound.get(), options.gain);
        ActiveVoice voice{Sound(sound.release()), std::make_shared<Playback>()};
        impl->voices.push_back(std::move(voice));
        return impl->voices.back().result;
    }

    bool Audio::stop(const Voice& voice)
    {
        const auto it = std::ranges::find(impl->voices, voice, &ActiveVoice::result);
        if (it == impl->voices.end())
            return false;
        it->result->state = PlaybackState::Stopped;
        impl->voices.erase(it);
        return true;
    }

    void Audio::update()
    {
        std::erase_if(impl->voices,
                      [](const ActiveVoice& voice)
                      {
                          if (voice.result->state == PlaybackState::Pending)
                          {
                              const auto result = ma_sound_start(voice.sound.get());
                              if (result != MA_SUCCESS)
                              {
                                  voice.result->state = PlaybackState::Failed;
                                  voice.result->error = ma_result_description(result);
                                  return true;
                              }
                              voice.result->state = PlaybackState::Playing;
                          }
                          if (!ma_sound_at_end(voice.sound.get()))
                              return false;
                          voice.result->state = PlaybackState::Finished;
                          return true;
                      });
    }

    bool Audio::renderOffline(std::span<float> stereo, std::string& error)
    {
        error.clear();
        if (stereo.size() % 2 != 0)
        {
            error = "Expected complete interleaved stereo frames";
            return false;
        }
        update();
        if (stereo.empty())
            return true;
        const auto result = ma_engine_read_pcm_frames(&impl->engine, stereo.data(), stereo.size() / 2, nullptr);
        if (result != MA_SUCCESS)
        {
            error = ma_result_description(result);
            return false;
        }
        update();
        return true;
    }
} // namespace gts::audio
