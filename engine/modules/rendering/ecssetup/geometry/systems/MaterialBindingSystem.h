#pragma once

#include "MaterialRuntimeAccess.h"

#include "RenderingControllerContext.h"
#include <vector>

#include "ECSControllerSystem.h"
#include "GeometryBindingLifecycle.h"
#include "MaterialBindingLifecycle.h"
#include "MaterialReferenceComponent.h"
#include "MaterialRuntime.h"

class MaterialBindingSystem : public ECSControllerSystem
{
    public:
    using Metrics = gts::rendering::MaterialBindingMetrics;

    void update(const EcsControllerContext& ctx) override;

    static Metrics getLastMetrics();

    private:
    static Metrics lastMetrics;
};
