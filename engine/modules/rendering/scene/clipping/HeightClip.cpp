#include "HeightClip.h"
#include <stdexcept>
#include "ActiveCameraViewStateComponent.h"
#include "CameraDescriptionComponent.h"
#include "ECSWorld.h"
namespace gts::rendering
{
    namespace
    {
        struct HeightClipComponent
        {
            glm::vec2 limits;
        };
    } // namespace
    void setHeightClip(ECSWorld& world, Entity camera, std::optional<glm::vec2> interval)
    {
        if (!world.hasComponent<CameraDescriptionComponent>(camera))
            throw std::invalid_argument("Height clipping needs a camera");
        if (interval && !(interval->x < interval->y))
            throw std::invalid_argument("Empty height interval");
        if (world.hasComponent<HeightClipComponent>(camera))
        {
            if (interval)
                world.getComponent<HeightClipComponent>(camera).limits = *interval;
            else
                world.removeComponent<HeightClipComponent>(camera);
        }
        else if (interval)
            world.addComponent(camera, HeightClipComponent{*interval});
    }
    glm::vec2 activeHeightClip(const ECSWorld& world)
    {
        if (world.hasAny<ActiveCameraViewStateComponent>())
        {
            const auto& view = world.getSingleton<ActiveCameraViewStateComponent>();
            if (view.valid && world.hasComponent<HeightClipComponent>(view.activeCamera))
                return world.getComponent<HeightClipComponent>(view.activeCamera).limits;
        }
        return {-1.e30f, 1.e30f};
    }
} // namespace gts::rendering
