#pragma once

#include "ECSControllerSystem.h"
#include "TransformWorldResolver.h"

namespace gts::transform
{
    class TransformSystem : public ECSControllerSystem
    {
        public:
        using Metrics = TransformResolveMetrics;

        static Metrics takeMetrics(ECSWorld& world);

        static void setDetailedMetricsEnabled(bool enabled);

        void update(const EcsControllerContext& ctx) override;

        private:
        TransformWorldResolver resolver;
    };
} // namespace gts::transform
