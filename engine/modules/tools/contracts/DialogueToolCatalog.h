#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace gts::tools
{
    enum class DialogueArgumentKind
    {
        Text,
        Integer,
        Boolean,
        Selection
    };

    struct DialogueArgument
    {
        std::string              key;
        std::string              label;
        DialogueArgumentKind     kind;
        std::vector<std::string> options{};
        bool                     optional = false;
    };

    struct DialogueOperation
    {
        std::string                   id;
        std::string                   label;
        std::string                   description;
        std::vector<DialogueArgument> arguments{};
        // A terminal choice hands control to the host, which can later restart this graph.
        std::string returnGraphId{};
    };

    struct DialogueToolCatalog
    {
        std::vector<DialogueOperation> actions;
        std::vector<DialogueOperation> conditions;
        std::filesystem::path          presentationDirectory;
        std::vector<std::string>       images;
    };
} // namespace gts::tools
