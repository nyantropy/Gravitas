#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>

namespace gts::tools
{
    struct SourceRevision
    {
        std::filesystem::file_time_type modified;
        std::uintmax_t                  size;

        bool operator==(const SourceRevision&) const = default;
    };

    std::optional<SourceRevision> sourceRevision(const std::filesystem::path& path);

    class PendingSave
    {
        public:
        PendingSave(std::filesystem::path destination, std::optional<SourceRevision> baseline);
        ~PendingSave();
        PendingSave(const PendingSave&)            = delete;
        PendingSave& operator=(const PendingSave&) = delete;

        const std::filesystem::path& stagingPath() const;
        void                         checkSource() const;
        SourceRevision               publish();

        private:
        std::filesystem::path         destination;
        std::optional<SourceRevision> baseline;
        std::filesystem::path         staging;
    };
} // namespace gts::tools
