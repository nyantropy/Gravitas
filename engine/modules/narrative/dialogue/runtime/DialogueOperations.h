#pragma once

#include <string>
#include <vector>

#include <optional>
#include <string_view>
#include "DialogueTypes.h"

namespace gts::dialogue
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

    struct DialogueOperations
    {
        std::vector<DialogueOperation> actions;
        std::vector<DialogueOperation> conditions;
    };

    std::optional<int>       parseInteger(std::string_view value);
    std::optional<bool>      parseBoolean(std::string_view value);
    const DialogueOperation* findOperation(const std::vector<DialogueOperation>& operations, const std::string& id);
    const DialogueOperation* dialogueHandoff(const DialogueOperations& catalog, const DialogueChoice& choice);
    const std::vector<std::string>& argumentOptions(const DialogueArgument& argument);
    bool                            validArgument(const DialogueArgument& argument, const std::string& value);
    void                            collectOperationIssues(const DialogueOperations&   catalog,
                                                           const DialogueGraph&        graph,
                                                           std::vector<DialogueIssue>& issues);
} // namespace gts::dialogue
