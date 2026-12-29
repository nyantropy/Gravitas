#include "VisualVisibility.h"

#include "ECSWorld.h"
#include "GeometryBindingLifecycle.h"
#include "HiddenVisualComponent.h"

namespace gts::rendering
{
    void setVisualVisible(ECSWorld& world, Entity entity, bool visible)
    {
        if (world.hasComponent<HiddenVisualComponent>(entity) != visible)
            return;
        if (visible)
            world.removeComponent<HiddenVisualComponent>(entity);
        else
            world.addComponent(entity, HiddenVisualComponent{});
        markMeshRepresentationDirty(world, entity);
    }
} // namespace gts::rendering
