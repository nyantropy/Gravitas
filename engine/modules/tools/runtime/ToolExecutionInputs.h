#pragma once

#include "RendererExecutionInputs.h"

class IResourceProvider;

namespace gts::tools
{
    struct ToolPreviewInputs
    {
        gts::rendering::RendererExecutionInputs execution;
        // The graphics backend supplies this borrow at startup and outlives both preview worlds.
        IResourceProvider* resources = nullptr;
    };

    struct ToolExecutionInputs
    {
        EcsSystemGroup                          timingGroup;
        ToolPreviewInputs                       preview;
    };
} // namespace gts::tools
