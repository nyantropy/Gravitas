#pragma once

#include <filesystem>
#include <memory>
#include <span>
#include <string>

namespace gts::audio
{
    class Clip;
    using ClipHandle = std::shared_ptr<const Clip>;

    enum class PlaybackState
    {
        Pending,
        Playing,
        Finished,
        Stopped,
        Failed
    };

    struct Playback
    {
        PlaybackState state = PlaybackState::Pending;
        std::string   error;
    };

    using Voice = std::shared_ptr<const Playback>;

    struct PlayOptions
    {
        bool  loop = false;
        float gain = 1.0f;
    };

    // Single control thread. A voice retains its final result independently of the audio runtime.
    class Audio
    {
        public:
        Audio();
        ~Audio();
        Audio(const Audio&)            = delete;
        Audio& operator=(const Audio&) = delete;

        ClipHandle loadClip(const std::filesystem::path& path, std::string& error);
        Voice      play(const ClipHandle& clip, const PlayOptions& options, std::string& error);
        bool       stop(const Voice& voice);
        void       update();
        bool       renderOffline(std::span<float> stereo, std::string& error);

        private:
        struct Impl;
        std::unique_ptr<Impl> impl;
    };
} // namespace gts::audio
