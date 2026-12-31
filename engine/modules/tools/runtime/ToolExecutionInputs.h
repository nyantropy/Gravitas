#pragma once

#include <filesystem>

#include "DialogueToolCatalog.h"
#include "MarkerToolCatalog.h"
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
        EcsSystemGroup                timingGroup;
        ToolPreviewInputs             preview;
        std::filesystem::path         dialogueDirectory;
        DialogueToolCatalog           dialogueCatalog;
        gts::tools::MarkerToolCatalog markerCatalog;
        std::filesystem::path         layoutPath;
    };
} // namespace gts::tools
