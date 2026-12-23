#include "VisualTint.h"

#include <stdexcept>
#include "ECSWorld.h"
#include "GeometryBindingLifecycle.h"
#include "ModelInstanceComponent.h"
#include "StaticMeshComponent.h"

namespace gts::rendering
{
    void setVisualTint(ECSWorld& world, Entity entity, const glm::vec4& tint)
    {
        if (world.hasComponent<ModelInstanceComponent>(entity))
        {
            world.getComponent<ModelInstanceComponent>(entity).tint = tint;
            return;
        }
        if (!world.hasComponent<StaticMeshComponent>(entity))
            throw std::invalid_argument("Visual tint requires a static mesh or model instance");

        auto& mesh = world.getComponent<StaticMeshComponent>(entity);
        if (mesh.tint != tint)
        {
            mesh.tint = tint;
            queueStaticMeshRefresh(world, entity);
        }
    }
} // namespace gts::rendering
