#pragma once

#include "DynamicMeshBindingSystem.h"
#include "MaterialBindingSystem.h"
#include "RenderGpuSystem.h"

class ECSWorld;

namespace gts::rendering
{
    struct RenderControllerMetrics
    {
        RenderGpuSystem::Metrics          gpu;
        DynamicMeshBindingSystem::Metrics dynamicMeshes;
        MaterialBindingSystem::Metrics    materials;
    };

    RenderControllerMetrics& renderControllerMetrics(ECSWorld& world);
} // namespace gts::rendering
