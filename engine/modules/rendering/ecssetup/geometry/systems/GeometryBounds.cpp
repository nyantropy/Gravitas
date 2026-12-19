#include "GeometryBounds.h"

#include "BoundsComponent.h"
#include "ECSWorld.h"
#include "GtsStaticVertex.h"

namespace gts::rendering
{
    bool updateMeshBounds(ECSWorld& world, Entity entity, std::span<const GtsStaticVertex> vertices)
    {
        if (!world.hasComponent<BoundsComponent>(entity) || vertices.empty())
            return false;

        glm::vec3 min = vertices.front().pos;
        glm::vec3 max = vertices.front().pos;
        for (const GtsStaticVertex& vertex : vertices)
        {
            min = glm::min(min, vertex.pos);
            max = glm::max(max, vertex.pos);
        }

        BoundsComponent& bounds = world.getComponent<BoundsComponent>(entity);
        bounds.min              = min;
        bounds.max              = max;
        return true;
    }
} // namespace gts::rendering
