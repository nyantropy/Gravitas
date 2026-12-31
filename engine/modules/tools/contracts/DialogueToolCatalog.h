#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "DialogueOperations.h"

namespace gts::tools
{
    struct DialogueImage
    {
        std::string id;
        std::string displayName;
        std::string path;
    };

    struct DialogueToolCatalog
    {
        dialogue::DialogueOperations operations;
        std::filesystem::path        presentationDirectory;
        std::vector<DialogueImage>   images;
    };
} // namespace gts::tools
