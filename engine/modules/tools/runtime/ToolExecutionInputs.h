#pragma once

#include <filesystem>

#include "DialoguePreviewConfig.h"
#include "DialogueToolCatalog.h"
#include "RendererExecutionInputs.h"
#include "RendererWorldInstaller.h"

namespace gts::tools
{
    struct ToolPreviewInputs
    {
        gts::rendering::RendererExecutionInputs execution;
        // The graphics backend supplies this borrow at startup and outlives both preview worlds.
        gts::rendering::RendererWorldInstaller renderer;
    };

    struct ToolExecutionInputs
    {
        EcsSystemGroup        timingGroup;
        ToolPreviewInputs     preview;
        std::filesystem::path dialogueDirectory;
        DialogueToolCatalog   dialogueCatalog;
        DialoguePreviewConfig dialoguePreview;
    };
} // namespace gts::tools
