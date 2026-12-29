#include "Audio.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>
#include <miniaudio.h>

namespace gts::audio
{
    namespace
    {
        bool finiteVector(const glm::vec3& value)
        {
            return std::isfinite(glm::dot(value, value));
        }

        constexpr auto   busCount   = static_cast<std::size_t>(Bus::Music) + 1;
        constexpr double sampleRate = 48000;

        bool validDuration(float seconds)
        {
            return seconds >= 0 && seconds * sampleRate <= std::numeric_limits<ma_uint32>::max();
        }

        bool validGain(float gain)
        {
            return std::isfinite(gain) && gain >= 0;
        }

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
            PlayOptions               options;
            bool                      stopping = false;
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
        OutputStatus                     status{};
        bool                             initialized = false;
        bool                             hasListener = false;
        std::vector<std::weak_ptr<Clip>> clips;
        std::vector<ActiveVoice>         voices;

        std::array<Sound, busCount> buses;
        std::array<bool, busCount>  paused{};
        std::size_t                 maxVoices;
        bool                        sceneSuspended = false;

        explicit Impl(AudioConfig settings);
        void collectFinished();
        ~Impl()
        {
            if (!initialized)
                return;
            if (status.output == Output::Device)
                ma_engine_stop(&engine);
            for (const auto& voice : voices)
                voice.result->state = PlaybackState::Stopped;
            voices.clear();
            for (auto i = buses.size(); i > 0; --i)
                buses[i - 1].reset();
            // Resource handles can outlive the resource manager that owns their PCM.
            for (const auto& weak : clips)
                if (const auto clip = weak.lock())
                    clip->source.reset();
            ma_engine_uninit(&engine);
        }
    };

    Audio::Impl::Impl(AudioConfig settings) : maxVoices(settings.maxVoices)
    {
        const auto output = settings.output;
        if (maxVoices == 0)
        {
            status.error = "Audio requires a positive voice limit";
            return;
        }
        status.output = output;
        if (output == Output::Disabled)
        {
            status.error = "Audio disabled";
            return;
        }
        auto config        = ma_engine_config_init();
        config.noDevice    = output == Output::Offline;
        config.noAutoStart = MA_TRUE;
        config.channels    = 2;
        config.sampleRate  = 48000;
        auto result        = ma_engine_init(&config, &engine);
        initialized        = result == MA_SUCCESS;
        if (initialized)
        {
            for (auto& bus : buses)
            {
                auto group = std::make_unique<ma_sound_group>();
                result     = ma_sound_group_init(&engine, MA_SOUND_FLAG_NO_PITCH, buses.front().get(), group.get());
                if (result != MA_SUCCESS)
                    break;
                bus.reset(group.release());
            }
        }
        if (result == MA_SUCCESS && output == Output::Device)
        {
            status.backend = ma_get_backend_name(ma_engine_get_device(&engine)->pContext->backend);
            result         = ma_engine_start(&engine);
        }
        if (result != MA_SUCCESS)
            status.error = ma_result_description(result);
    }

    Audio::Audio(AudioConfig config) : impl(std::make_unique<Impl>(config)) {}

    Audio::~Audio() = default;

    const OutputStatus& Audio::outputStatus() const
    {
        return impl->status;
    }

    bool Audio::setListener(const Listener& listener)
    {
        const auto right = glm::cross(listener.forward, listener.up);
        if (!impl->status.error.empty() || !finiteVector(listener.position) || !finiteVector(listener.forward) ||
            !finiteVector(right) || glm::length(right) < 0.00001f || glm::length(listener.forward) < 0.00001f)
            return false;
        const auto  forward = glm::normalize(listener.forward);
        const auto  up      = glm::cross(glm::normalize(right), forward);
        const auto& p       = listener.position;
        ma_engine_listener_set_position(&impl->engine, 0, p.x, p.y, p.z);
        ma_engine_listener_set_direction(&impl->engine, 0, forward.x, forward.y, forward.z);
        ma_engine_listener_set_world_up(&impl->engine, 0, up.x, up.y, up.z);
        impl->hasListener = true;
        return true;
    }

    bool Audio::setPosition(const Voice& voice, const glm::vec3& position)
    {
        const auto it = std::ranges::find(impl->voices, voice, &ActiveVoice::result);
        if (it == impl->voices.end() || !it->options.source || !finiteVector(position))
            return false;
        ma_sound_set_position(it->sound.get(), position.x, position.y, position.z);
        return true;
    }

    ClipHandle Audio::loadClip(const std::filesystem::path& path, std::string& error)
    {
        error = impl->status.error;
        if (!error.empty())
            return {};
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

    void Audio::Impl::collectFinished()
    {
        std::erase_if(voices,
                      [](const ActiveVoice& voice)
                      {
                          if (ma_sound_at_end(voice.sound.get()))
                              voice.result->state = PlaybackState::Finished;
                          else if (voice.stopping && !ma_sound_is_playing(voice.sound.get()))
                              voice.result->state = PlaybackState::Stopped;
                          else
                              return false;
                          return true;
                      });
    }

    Voice Audio::play(const ClipHandle& clip, const PlayOptions& options, std::string& error)
    {
        error = impl->status.error;
        if (!error.empty())
            return {};
        if (!clip || !clip->source || ma_sound_get_engine(clip->source.get()) != &impl->engine)
        {
            error = "Clip does not belong to this audio runtime";
            return {};
        }
        if (!validGain(options.gain))
        {
            error = "Invalid voice gain";
            return {};
        }

        const auto bus = static_cast<std::size_t>(options.bus);
        if (bus >= busCount || (options.lifetime == Lifetime::Engine && options.source))
        {
            error = "Invalid bus or spatial engine-lifetime voice";
            return {};
        }
        if (options.source)
        {
            const auto& source = *options.source;
            if (clip->channels != 1 || !finiteVector(source.position) || !std::isfinite(source.nearMetres) ||
                !std::isfinite(source.farMetres) || source.nearMetres <= 0 || source.farMetres <= source.nearMetres)
            {
                error = "Point sources require mono audio, a finite position and 0 < near < far";
                return {};
            }
        }
        if (impl->voices.size() >= impl->maxVoices)
            impl->collectFinished();
        auto victim = impl->voices.end();
        if (impl->voices.size() >= impl->maxVoices)
        {
            // Voices stay in start order, so a tie picks the oldest.
            victim = std::ranges::min_element(impl->voices,
                                              {},
                                              [](const ActiveVoice& voice)
                                              {
                                                  return voice.options.priority;
                                              });
            if (victim->options.priority >= options.priority)
            {
                error = "Audio voice limit reached";
                return {};
            }
        }
        auto       sound = std::make_unique<ma_sound>();
        const auto result =
            ma_sound_init_copy(&impl->engine,
                               clip->source.get(),
                               MA_SOUND_FLAG_NO_PITCH | (options.source ? 0 : MA_SOUND_FLAG_NO_SPATIALIZATION),
                               impl->buses[bus].get(),
                               sound.get());
        if (result != MA_SUCCESS)
        {
            error = ma_result_description(result);
            return {};
        }
        if (options.source)
        {
            const auto& source = *options.source;
            const auto& p      = source.position;
            ma_sound_set_attenuation_model(sound.get(), ma_attenuation_model_linear);
            ma_sound_set_min_distance(sound.get(), source.nearMetres);
            ma_sound_set_max_distance(sound.get(), source.farMetres);
            ma_sound_set_doppler_factor(sound.get(), 0);
            ma_sound_set_position(sound.get(), p.x, p.y, p.z);
        }
        ma_sound_set_looping(sound.get(), options.loop);
        ma_sound_set_fade_in_pcm_frames(sound.get(), options.gain, options.gain, 0);
        ActiveVoice voice{Sound(sound.release()), std::make_shared<Playback>(), options};
        if (victim != impl->voices.end())
        {
            victim->result->state = PlaybackState::Preempted;
            impl->voices.erase(victim);
        }
        impl->voices.push_back(std::move(voice));
        return impl->voices.back().result;
    }

    void Audio::closeScene()
    {
        impl->hasListener    = false;
        impl->sceneSuspended = false;
        std::erase_if(impl->voices,
                      [](const ActiveVoice& voice)
                      {
                          if (voice.options.lifetime == Lifetime::Engine &&
                              voice.result->state != PlaybackState::Pending)
                              return false;
                          voice.result->state = PlaybackState::Stopped;
                          return true;
                      });
    }

    void Audio::suspendScene(bool suspended)
    {
        impl->sceneSuspended = suspended;
    }

    bool Audio::setBusPaused(Bus bus, bool paused)
    {
        const auto index = static_cast<std::size_t>(bus);
        if (index >= busCount || !impl->status.error.empty())
            return false;
        impl->paused[index] = paused;
        return true;
    }

    bool Audio::setBusGain(Bus bus, float gain, float seconds)
    {
        const auto index = static_cast<std::size_t>(bus);
        if (index >= busCount || !impl->status.error.empty() || !validGain(gain) || !validDuration(seconds))
            return false;
        ma_sound_group_set_fade_in_pcm_frames(
            impl->buses[index].get(), seconds == 0 ? gain : -1, gain, static_cast<ma_uint64>(seconds * sampleRate));
        return true;
    }

    bool Audio::setGain(const Voice& voice, float gain, float seconds)
    {
        const auto it = std::ranges::find(impl->voices, voice, &ActiveVoice::result);
        if (it == impl->voices.end() || it->stopping || !validGain(gain) || !validDuration(seconds))
            return false;
        float start = seconds == 0 ? gain : -1;
        if (seconds > 0 && voice->state == PlaybackState::Pending)
            start = it->options.gain;
        ma_sound_set_fade_in_pcm_frames(it->sound.get(), start, gain, static_cast<ma_uint64>(seconds * sampleRate));
        return true;
    }

    bool Audio::stop(const Voice& voice, float seconds)
    {
        const auto it = std::ranges::find(impl->voices, voice, &ActiveVoice::result);
        if (it == impl->voices.end() || !validDuration(seconds))
            return false;
        if (seconds > 0 && voice->state == PlaybackState::Playing)
        {
            if (ma_sound_stop_with_fade_in_pcm_frames(it->sound.get(), static_cast<ma_uint64>(seconds * sampleRate)) !=
                MA_SUCCESS)
                return false;
            it->stopping = true;
            return true;
        }
        it->result->state = PlaybackState::Stopped;
        impl->voices.erase(it);
        return true;
    }

    void Audio::update()
    {
        if (!impl->status.error.empty())
            return;
        if (impl->status.output == Output::Device && !ma_device_is_started(ma_engine_get_device(&impl->engine)))
        {
            impl->status.error = "Audio device stopped";
            for (const auto& voice : impl->voices)
            {
                voice.result->state = PlaybackState::Failed;
                voice.result->error = impl->status.error;
            }
            impl->voices.clear();
            return;
        }
        impl->collectFinished();
        std::erase_if(impl->voices,
                      [this](const ActiveVoice& voice)
                      {
                          if (voice.stopping || (voice.options.source && !impl->hasListener))
                              return false;
                          auto*      sound  = voice.sound.get();
                          auto&      state  = voice.result->state;
                          const bool paused = impl->paused.front() ||
                                              impl->paused[static_cast<std::size_t>(voice.options.bus)] ||
                                              (impl->sceneSuspended && voice.options.lifetime == Lifetime::Scene);
                          const auto target = paused ? PlaybackState::Paused : PlaybackState::Playing;
                          if (state == target)
                              return false;
                          const auto result = paused ? ma_sound_stop(sound) : ma_sound_start(sound);
                          if (result != MA_SUCCESS)
                          {
                              state               = PlaybackState::Failed;
                              voice.result->error = ma_result_description(result);
                              return true;
                          }
                          state = target;
                          return false;
                      });
    }

    bool Audio::renderOffline(std::span<float> stereo, std::string& error)
    {
        error = impl->status.error;
        if (!error.empty())
            return false;
        if (impl->status.output != Output::Offline)
        {
            error = "Offline rendering requires offline output";
            return false;
        }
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
