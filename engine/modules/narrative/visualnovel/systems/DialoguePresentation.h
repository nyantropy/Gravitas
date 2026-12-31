#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "DialogueTypes.h"
#include "GlmConfig.h"

namespace gts::vn
{
    enum class DialogueMode
    {
        World,
        VisualNovel,
        Ambient
    };

    struct DialoguePortrait
    {
        std::string image;
        glm::vec2   position{.5f, .5f};
        glm::vec2   size{.36f, .9f};

        bool operator==(const DialoguePortrait&) const = default;
    };

    struct DialogueStage
    {
        std::string                   background;
        std::vector<DialoguePortrait> portraits;

        bool operator==(const DialogueStage&) const = default;
    };

    struct DialogueCue
    {
        std::optional<DialogueMode> mode;
        int                         stage         = 0;
        float                       fadeSeconds   = 0;
        int                         portrait      = 0;
        float                       appearSeconds = 0;
        float                       shakeSeconds  = 0;
        float                       amplitude     = .006f;
        float                       frequency     = 24;
    };

    struct DialoguePresentation
    {
        std::string                        assetId;
        std::map<std::string, std::string> imagePaths;
        DialogueMode                       mode = DialogueMode::World;
        std::vector<DialogueStage>         stages{1};
        std::map<std::string, DialogueCue> nodes;

        const DialogueCue& cue(const std::string& id) const;
        std::string        ambientConflict(const dialogue::DialogueGraph& graph) const;
        void validate(const dialogue::DialogueGraph& graph,
                      dialogue::DialogueReadMode     validationMode = dialogue::DialogueReadMode::Playback) const;
        static DialoguePresentation
             load(const std::filesystem::path&   path,
                  const dialogue::DialogueGraph& graph,
                  dialogue::DialogueReadMode     validationMode = dialogue::DialogueReadMode::Playback);
        void save(const std::filesystem::path& path, const dialogue::DialogueGraph& graph) const;
    };

    struct DialoguePresentationsComponent
    {
        std::map<std::string, DialoguePresentation> graphs;
    };
} // namespace gts::vn
