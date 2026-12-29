#include "Audio.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <list>
#include <utility>
#include <vector>
#include <miniaudio.h>
#include "Clip.h"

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
            return seconds == 0 ||
                   (seconds * sampleRate >= 1 && seconds * sampleRate <= std::numeric_limits<ma_uint32>::max());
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
            // Detach the sound before releasing its independently positioned source.
            Source                    cursor;
            Sound                     sound;
            ClipHandle                clip;
            std::shared_ptr<Playback> result = std::make_shared<Playback>();
            PlayOptions               options;
            bool                      submitted   = false;
            bool                      stopping    = false;
            float                     initialGain = 1;
            Voice                     fadeFrom;
            ma_uint64                 fadeFrames = 0;

            bool fadeOut(ma_uint64 frames)
            {
                if (ma_sound_stop_with_fade_in_pcm_frames(sound.get(), frames) != MA_SUCCESS)
                    return false;
                stopping = true;
                return true;
            }
        };
    } // namespace

    struct Audio::Impl
    {
        ma_engine                             engine{};
        OutputStatus                          status{};
        bool                                  initialized = false;
        bool                                  hasListener = false;
        ma_uint64                             deviceFrame = 0;
        std::chrono::steady_clock::time_point lastProgress{};
        std::vector<std::weak_ptr<Clip>>      clips;
        std::list<ActiveVoice>                voices;

        std::array<Sound, busCount> buses;
        std::array<bool, busCount>  paused{};
        std::size_t                 maxVoices;
        bool                        sceneSuspended = false;

        explicit Impl(AudioConfig settings);
        ClipHandle load(const std::filesystem::path& path, bool stream, std::string& error);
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
                {
                    clip->resident.reset();
                    clip->owner = nullptr;
                }
            ma_engine_uninit(&engine);
        }
    };

    Audio::Impl::Impl(AudioConfig settings) : maxVoices(settings.maxVoices)
    {
        const auto output = settings.output;
        status.output     = output;
        if (maxVoices == 0)
        {
            status.error = "Audio requires a positive voice limit";
            return;
        }
        if (output == Output::Disabled)
        {
            status.error = "Audio disabled";
            return;
        }
        auto config        = ma_engine_config_init();
        config.noDevice    = output == Output::Offline;
        config.noAutoStart = MA_TRUE;
        config.channels    = 2;
        config.sampleRate  = sampleRate;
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
            status.backend = ma_get_backend_name(ma_device_get_context(ma_engine_get_device(&engine))->backend);
            result         = ma_engine_start(&engine);
            lastProgress   = std::chrono::steady_clock::now();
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
        it->options.source->position = position;
        if (it->sound)
            ma_sound_set_position(it->sound.get(), position.x, position.y, position.z);
        return true;
    }

    ClipHandle Audio::loadClip(const std::filesystem::path& path, std::string& error)
    {
        return impl->load(path, false, error);
    }

    ClipHandle Audio::openStream(const std::filesystem::path& path, std::string& error)
    {
        return impl->load(path, true, error);
    }

    ClipHandle Audio::Impl::load(const std::filesystem::path& path, bool stream, std::string& error)
    {
        error = status.error;
        if (!error.empty())
            return {};
        auto       clip   = std::make_shared<Clip>();
        const auto result = clip->prepare(*ma_engine_get_resource_manager(&engine), path, stream);
        if (result != MA_SUCCESS || (clip->channels != 1 && clip->channels != 2))
        {
            error = path.string() + ": " +
                    (result == MA_SUCCESS ? "expected mono or stereo audio" : ma_result_description(result));
            return {};
        }
        std::erase_if(clips,
                      [](const auto& weak)
                      {
                          return weak.expired();
                      });
        clips.emplace_back(clip);
        return clip;
    }

    void Audio::collectFinished()
    {
        std::erase_if(impl->voices,
                      [](const ActiveVoice& voice)
                      {
                          if (voice.result->state == PlaybackState::Failed)
                              return true;
                          if (!voice.sound)
                              return false;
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
        if (!clip || clip->owner != ma_engine_get_resource_manager(&impl->engine))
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
            collectFinished();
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
        ActiveVoice voice;
        voice.clip        = clip;
        voice.options     = options;
        voice.initialGain = options.gain;
        const auto result = clip->createCursor(options.loop, voice.cursor);
        if (result != MA_SUCCESS)
        {
            error = clip->path.string() + ": " + ma_result_description(result);
            return {};
        }
        if (victim != impl->voices.end())
        {
            victim->result->state = PlaybackState::Preempted;
            impl->voices.erase(victim);
        }
        impl->voices.push_back(std::move(voice));
        return impl->voices.back().result;
    }

    Voice Audio::crossfade(const Voice& outgoing, const ClipHandle& next, float seconds, std::string& error)
    {
        collectFinished();
        const auto it = std::ranges::find(impl->voices, outgoing, &ActiveVoice::result);
        if (it == impl->voices.end() || outgoing->state != PlaybackState::Playing || it->stopping ||
            it->options.source || !validDuration(seconds) || seconds <= 0)
        {
            error = "Crossfade requires a playing non-spatial voice and positive duration";
            return {};
        }
        if (impl->voices.size() >= impl->maxVoices)
        {
            error = "Crossfade requires a free voice";
            return {};
        }
        const auto incoming = play(next, it->options, error);
        if (!incoming)
            return {};
        auto& pending       = impl->voices.back();
        pending.fadeFrom    = outgoing;
        pending.initialGain = 0;
        pending.fadeFrames  = static_cast<ma_uint64>(seconds * sampleRate);
        return incoming;
    }

    void Audio::closeScene()
    {
        impl->hasListener    = false;
        impl->sceneSuspended = false;
        std::erase_if(impl->voices,
                      [](const ActiveVoice& voice)
                      {
                          if (voice.options.lifetime == Lifetime::Engine && voice.submitted)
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
        const auto frames = static_cast<ma_uint64>(seconds * sampleRate);
        if (!it->sound)
        {
            if (it->fadeFrom)
                return false;
            it->initialGain = frames == 0 ? gain : it->options.gain;
            it->fadeFrames  = frames;
        }
        else
            ma_sound_set_fade_in_pcm_frames(it->sound.get(), frames == 0 ? gain : -1, gain, frames);
        it->options.gain = gain;
        return true;
    }

    bool Audio::stop(const Voice& voice, float seconds)
    {
        const auto it = std::ranges::find(impl->voices, voice, &ActiveVoice::result);
        if (it == impl->voices.end() || !validDuration(seconds))
            return false;
        if (seconds > 0 && voice->state == PlaybackState::Playing)
            return it->fadeOut(static_cast<ma_uint64>(seconds * sampleRate));
        it->result->state = PlaybackState::Stopped;
        impl->voices.erase(it);
        return true;
    }

    void Audio::update()
    {
        if (!impl->status.error.empty())
            return;
        if (impl->status.output == Output::Device)
        {
            // A disconnected Pulse server can leave the device marked started with no callbacks.
            const auto frame = ma_engine_get_time_in_pcm_frames(&impl->engine);
            const auto now   = std::chrono::steady_clock::now();
            if (frame != impl->deviceFrame)
            {
                impl->deviceFrame  = frame;
                impl->lastProgress = now;
            }
            if (!ma_device_is_started(ma_engine_get_device(&impl->engine)))
                impl->status.error = "Audio device stopped";
            else if (now - impl->lastProgress >= std::chrono::seconds(1))
                impl->status.error = "Audio device stopped requesting samples";
        }
        if (!impl->status.error.empty())
        {
            for (const auto& voice : impl->voices)
            {
                voice.result->state = PlaybackState::Failed;
                voice.result->error = impl->status.error;
            }
            impl->voices.clear();
            return;
        }
        for (auto& voice : impl->voices)
        {
            voice.submitted = true;
            if (voice.stopping || (voice.options.source && !impl->hasListener))
                continue;
            const auto bus    = static_cast<std::size_t>(voice.options.bus);
            const bool paused = impl->paused.front() || impl->paused[bus] ||
                                (impl->sceneSuspended && voice.options.lifetime == Lifetime::Scene);
            auto&      state  = voice.result->state;
            if (!voice.sound)
            {
                const auto ready = ma_resource_manager_data_source_result(voice.cursor.get());
                if (ready == MA_BUSY)
                    continue;
                if (ready != MA_SUCCESS)
                {
                    state               = PlaybackState::Failed;
                    voice.result->error = voice.clip->path.string() + ": " + ma_result_description(ready);
                    continue;
                }
                if (paused)
                    continue;
                auto       sound = std::make_unique<ma_sound>();
                const auto flags =
                    MA_SOUND_FLAG_NO_PITCH | (voice.options.source ? 0 : MA_SOUND_FLAG_NO_SPATIALIZATION);
                const auto result = ma_sound_init_from_data_source(
                    &impl->engine, voice.cursor.get(), flags, impl->buses[bus].get(), sound.get());
                if (result != MA_SUCCESS)
                {
                    state               = PlaybackState::Failed;
                    voice.result->error = ma_result_description(result);
                    continue;
                }
                voice.sound.reset(sound.release());
                if (voice.options.source)
                {
                    const auto& source = *voice.options.source;
                    const auto& p      = source.position;
                    ma_sound_set_attenuation_model(voice.sound.get(), ma_attenuation_model_linear);
                    ma_sound_set_min_distance(voice.sound.get(), source.nearMetres);
                    ma_sound_set_max_distance(voice.sound.get(), source.farMetres);
                    ma_sound_set_doppler_factor(voice.sound.get(), 0);
                    ma_sound_set_position(voice.sound.get(), p.x, p.y, p.z);
                }
                ma_sound_set_looping(voice.sound.get(), voice.options.loop);
                ma_sound_set_fade_in_pcm_frames(
                    voice.sound.get(), voice.initialGain, voice.options.gain, voice.fadeFrames);
            }
            const auto target = paused ? PlaybackState::Paused : PlaybackState::Playing;
            if (state == target || ma_sound_at_end(voice.sound.get()))
                continue;
            const auto result = paused ? ma_sound_stop(voice.sound.get()) : ma_sound_start(voice.sound.get());
            if (result != MA_SUCCESS)
            {
                state               = PlaybackState::Failed;
                voice.result->error = ma_result_description(result);
                continue;
            }
            state = target;
            if (voice.fadeFrom)
            {
                const auto old = std::ranges::find(impl->voices, voice.fadeFrom, &ActiveVoice::result);
                if (old != impl->voices.end() && !old->stopping && !old->fadeOut(voice.fadeFrames))
                {
                    state               = PlaybackState::Failed;
                    voice.result->error = "Could not fade the previous voice";
                }
                voice.fadeFrom.reset();
            }
        }
        collectFinished();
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
