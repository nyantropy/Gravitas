#pragma once

#include <filesystem>
#include <memory>
#include <miniaudio.h>

namespace gts::audio
{
    struct SourceDeleter
    {
        void operator()(ma_resource_manager_data_source* source) const;
    };
    using Source = std::unique_ptr<ma_resource_manager_data_source, SourceDeleter>;

    class Clip
    {
        public:
        ma_resource_manager*  owner = nullptr;
        std::filesystem::path path;
        ma_uint32             channels       = 0;
        bool                  fitsStreamPage = false;
        Source                resident;

        ma_result prepare(ma_resource_manager& manager, const std::filesystem::path& file, bool stream);
        ma_result createCursor(bool loop, Source& cursor) const;
    };
} // namespace gts::audio
