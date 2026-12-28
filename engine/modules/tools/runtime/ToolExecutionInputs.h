#pragma once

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
        EcsSystemGroup    timingGroup;
        ToolPreviewInputs preview;
    };
} // namespace gts::tools
