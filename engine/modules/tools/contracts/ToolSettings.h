#pragma once

#include <filesystem>

#include "DialoguePreviewConfig.h"
#include "DialogueToolCatalog.h"

// settings for our shitty tooling
struct ToolSettings
{
    // whether engine-owned editor/tool controllers run around the active scene
    bool enabled = true;

    // whether the F3 debug overlay is visible by default on startup
    bool debugOverlayEnabledByDefault = false;

    // Host-owned source directory. Empty disables dialogue discovery.
    std::filesystem::path             dialogueDirectory;
    gts::tools::DialogueToolCatalog   dialogueCatalog;
    gts::tools::DialoguePreviewConfig dialoguePreview;
};
