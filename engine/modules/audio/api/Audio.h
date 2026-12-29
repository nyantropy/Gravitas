#pragma once

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include "GlmConfig.h"

namespace gts::audio
{
    enum class Output
    {
        Disabled,
        Offline,
        Device
    };

    struct AudioConfig
    {
        Output      output    = Output::Disabled;
        std::size_t maxVoices = 64;
    };

    struct OutputStatus
    {
        Output      output;
        std::string backend;
        std::string error;
    };

    struct Listener
    {
        glm::vec3 position{};
        glm::vec3 forward{0, 0, -1};
        glm::vec3 up{0, 1, 0};
    };

    struct PointSource
    {
        glm::vec3 position;
        float     nearMetres;
        float     farMetres;
    };

    class Clip;
    using ClipHandle = std::shared_ptr<const Clip>;

    enum class PlaybackState
    {
        Pending,
        Playing,
        Paused,
        Finished,
        Stopped,
        Preempted,
        Failed
    };

    struct Playback
    {
        PlaybackState state = PlaybackState::Pending;
        std::string   error;
    };

    using Voice = std::shared_ptr<const Playback>;

    enum class Bus
    {
        Master,
        Effects,
        Voice,
        Ambience,
        Music
    };

    enum class Lifetime
    {
        Scene,
        Engine
    };

    struct PlayOptions
    {
        Bus                        bus      = Bus::Effects;
        Lifetime                   lifetime = Lifetime::Scene;
        int                        priority = 0;
        bool                       loop     = false;
        float                      gain     = 1.0f;
        std::optional<PointSource> source;
    };

    // Single control thread. A voice retains its final result independently of the audio runtime.
    class Audio
    {
        public:
        explicit Audio(AudioConfig config = {Output::Offline});
        ~Audio();
        Audio(const Audio&)            = delete;
        Audio& operator=(const Audio&) = delete;

        ClipHandle          loadClip(const std::filesystem::path& path, std::string& error);
        ClipHandle          openStream(const std::filesystem::path& path, std::string& error);
        Voice               crossfade(const Voice& outgoing, const ClipHandle& next, float seconds, std::string& error);
        Voice               play(const ClipHandle& clip, const PlayOptions& options, std::string& error);
        bool                stop(const Voice& voice, float seconds = 0);
        bool                setGain(const Voice& voice, float gain, float seconds = 0);
        bool                setBusGain(Bus bus, float gain, float seconds = 0);
        bool                setBusPaused(Bus bus, bool paused);
        const OutputStatus& outputStatus() const;
        bool                setListener(const Listener& listener);
        bool                setPosition(const Voice& voice, const glm::vec3& position);
        void                update();
        bool                renderOffline(std::span<float> stereo, std::string& error);

        private:
        friend class AudioRuntime;
        void collectFinished();
        void closeScene();
        void suspendScene(bool suspended);
        struct Impl;
        std::unique_ptr<Impl> impl;
    };
} // namespace gts::audio
