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
        std::array<Entity, DebugDrawColorCount> batchEntities;
        std::array<bool, DebugDrawColorCount>   batchCacheValid{};
        std::array<size_t, DebugDrawColorCount> batchHashes{};
        std::array<size_t, DebugDrawColorCount> batchLineCounts{};
    };
} // namespace gts::debugdraw
