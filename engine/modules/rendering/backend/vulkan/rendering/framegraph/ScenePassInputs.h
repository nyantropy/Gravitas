#pragma once

#include <vulkan/vulkan.h>

#include "RenderViewport.h"
#include "SceneRenderInputs.h"

class GtsFrameGraph;

enum class SceneSource
{
    RuntimeWorld,
    EditorPreview
};

struct ScenePassInputs
{
    SceneRenderInputs  scene;
    RenderViewportRect viewport;
};

ScenePassInputs scenePassInputs(const GtsFrameGraph& graph, SceneSource source, VkExtent2D extent);
