#pragma once
#include "DebugDrawQueueComponent.h"
#include "ECSControllerSystem.h"
#include "Entity.h"
#include <array>
#include <cstddef>
#include <limits>
namespace gts::debugdraw
{
    class DebugDrawSystem : public ECSControllerSystem
    {
        public:
        DebugDrawSystem();
        void update(const EcsControllerContext& ctx) override;

        private:
        static constexpr EntityId               InvalidEntityId = std::numeric_limits<EntityId>::max();
        static bool                             isBatchEntityAlive(ECSWorld& world, Entity entity);
        void                                    destroyBatch(ECSWorld& world, size_t index);
        std::array<Entity, DebugDrawBatchCount> batchEntities;
        std::array<bool, DebugDrawBatchCount>   batchCacheValid{};
        std::array<size_t, DebugDrawBatchCount> batchHashes{};
        std::array<size_t, DebugDrawBatchCount> batchLineCounts{};
    };
} // namespace gts::debugdraw
