#pragma once

#include <string>
#include <vector>

#include "DialogueToolCatalog.h"
#include "DialogueTypes.h"

namespace gts::tools
{
    const DialogueOperation* findOperation(const std::vector<DialogueOperation>& operations, const std::string& id);
    const DialogueOperation* dialogueHandoff(const DialogueToolCatalog&      catalog,
                                             const dialogue::DialogueChoice& choice);
    const std::vector<std::string>& argumentOptions(const DialogueArgument& argument);
    bool                            validArgument(const DialogueArgument& argument, const std::string& value);
    void                            collectOperationIssues(const DialogueToolCatalog&            catalog,
                                                           const dialogue::DialogueGraph&        graph,
                                                           std::vector<dialogue::DialogueIssue>& issues);
} // namespace gts::tools
