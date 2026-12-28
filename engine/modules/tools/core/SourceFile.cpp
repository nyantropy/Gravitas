#include "SourceFile.h"

#include <stdexcept>
#include <system_error>
#include <utility>

namespace gts::tools
{
    namespace fs = std::filesystem;

    std::optional<SourceRevision> sourceRevision(const fs::path& path)
    {
        const auto status = fs::symlink_status(path);
        if (status.type() == fs::file_type::not_found)
            return std::nullopt;
        if (!fs::is_regular_file(status))
            throw std::runtime_error("Expected a regular file at " + path.string());
        return SourceRevision{fs::last_write_time(path), fs::file_size(path)};
    }

    PendingSave::PendingSave(fs::path path, std::optional<SourceRevision> expected)
        : destination(std::move(path)), baseline(expected), staging(destination)
    {
        staging += ".pending";
        if (sourceRevision(staging))
            throw std::runtime_error("Save already pending at " + staging.string());
        if (!destination.parent_path().empty())
            fs::create_directories(destination.parent_path());
    }

    PendingSave::~PendingSave()
    {
        if (!staging.empty())
        {
            std::error_code ignored;
            fs::remove(staging, ignored);
        }
    }

    const fs::path& PendingSave::stagingPath() const
    {
        return staging;
    }

    void PendingSave::checkSource() const
    {
        if (sourceRevision(destination) != baseline)
            throw std::runtime_error("Source file changed on disk. Reload before saving " + destination.string());
    }

    SourceRevision PendingSave::publish()
    {
        const auto revision = sourceRevision(staging).value();
        checkSource();
        fs::rename(staging, destination);
        staging.clear();
        return revision;
    }
} // namespace gts::tools
