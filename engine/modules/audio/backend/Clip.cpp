#include "Clip.h"

namespace gts::audio
{
    void SourceDeleter::operator()(ma_resource_manager_data_source* source) const
    {
        ma_resource_manager_data_source_uninit(source);
        delete source;
    }

    ma_result Clip::prepare(ma_resource_manager& manager, const std::filesystem::path& file, bool stream)
    {
        owner = &manager;
        path  = file;
        if (stream)
        {
            // Each playback opens its own cursor asynchronously.
            ma_decoder decoder{};
#ifdef _WIN32
            const auto result = ma_decoder_init_file_w(file.c_str(), nullptr, &decoder);
#else
            const auto result = ma_decoder_init_file(file.c_str(), nullptr, &decoder);
#endif
            if (result != MA_SUCCESS)
                return result;
            channels                = decoder.outputChannels;
            ma_uint64  frames       = 0;
            const auto lengthResult = ma_decoder_get_length_in_pcm_frames(&decoder, &frames);
            const auto rate         = decoder.outputSampleRate;
            const auto closeResult  = ma_decoder_uninit(&decoder);
            if (lengthResult != MA_SUCCESS)
                return lengthResult;
            if (frames == 0)
                return MA_INVALID_FILE;
            fitsStreamPage = frames <= rate;
            return closeResult;
        }

        auto data = std::make_unique<ma_resource_manager_data_source>();
#ifdef _WIN32
        const auto result = ma_resource_manager_data_source_init_w(
            owner, file.c_str(), MA_RESOURCE_MANAGER_DATA_SOURCE_FLAG_DECODE, nullptr, data.get());
#else
        const auto result = ma_resource_manager_data_source_init(
            owner, file.c_str(), MA_RESOURCE_MANAGER_DATA_SOURCE_FLAG_DECODE, nullptr, data.get());
#endif
        if (result != MA_SUCCESS)
            return result;
        resident.reset(data.release());
        return ma_data_source_get_data_format(resident.get(), nullptr, &channels, nullptr, nullptr, 0);
    }

    ma_result Clip::createCursor(bool loop, Source& cursor) const
    {
        auto      data = std::make_unique<ma_resource_manager_data_source>();
        ma_result result;
        if (resident)
            result = ma_resource_manager_data_source_init_copy(owner, resident.get(), data.get());
        else
        {
            auto config = ma_resource_manager_data_source_config_init();
#ifdef _WIN32
            config.pFilePathW = path.c_str();
#else
            config.pFilePath = path.c_str();
#endif
            // A sub-second loop can exhaust both partial pages before a refill. Decoding it
            // once costs at most one of miniaudio's one-second pages and avoids repeat seeks.
            const auto mode  = loop && fitsStreamPage ? MA_RESOURCE_MANAGER_DATA_SOURCE_FLAG_DECODE
                                                      : MA_RESOURCE_MANAGER_DATA_SOURCE_FLAG_STREAM;
            config.flags     = mode | MA_RESOURCE_MANAGER_DATA_SOURCE_FLAG_ASYNC;
            config.isLooping = loop;
            result           = ma_resource_manager_data_source_init_ex(owner, &config, data.get());
        }
        if (result == MA_SUCCESS)
            cursor.reset(data.release());
        return result;
    }
} // namespace gts::audio
