#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "DialogueOperations.h"

namespace gts::tools
{
    struct DialogueToolCatalog
    {
        dialogue::DialogueOperations operations;
        std::filesystem::path        presentationDirectory;
        std::vector<std::string>     images;
    };
} // namespace gts::tools
