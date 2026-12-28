#include "TransformSystem.h"
#include "TransformWorldState.h"

#include <utility>

namespace gts::transform
{
    TransformSystem::Metrics TransformSystem::takeMetrics(ECSWorld& world)
    {
        return std::exchange(transformWorldState(world).controllerMetrics, {});
    }

    void TransformSystem::setDetailedMetricsEnabled(bool enabled)
    {
        TransformWorldResolver::setDetailedMetricsEnabled(enabled);
    }

    void TransformSystem::update(const EcsControllerContext& ctx)
    {
        transformWorldState(ctx.world).controllerMetrics = resolver.resolve(ctx.world);
    }
} // namespace gts::transform
