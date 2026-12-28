#pragma once

#include <filesystem>
#include <map>
#include <string>

#include "DialogueTypes.h"
#include "GlmConfig.h"

namespace gts::dialogue
{
    struct DialogueGraphDocument
    {
        DialogueGraph                    graph;
        std::map<std::string, glm::vec2> positions;

        static DialogueGraphDocument load(const std::filesystem::path& path,
                                          DialogueReadMode             mode = DialogueReadMode::Playback);
        void                         save(const std::filesystem::path& path) const;
    };
} // namespace gts::dialogue
