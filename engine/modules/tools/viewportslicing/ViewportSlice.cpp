#include "ViewportSlice.h"
#include "WorkingPlanes.h"
#include "ToolPane.h"
#include "ToolPropertyTypes.h"
#include <stdexcept>
#include "ActiveCameraViewStateComponent.h"
#include "EngineToolWorkspaceComponent.h"
#include "EngineToolCameraStateComponent.h"
#include "CameraDescriptionComponent.h"
#include "ECSWorld.h"
#include "clipping/HeightClip.h"
namespace gts::tools
{
    void ViewportSlice::publish(ECSWorld& world) const
    {
        if (world.hasAny<ActiveCameraViewStateComponent>())
        {
            const auto& view     = world.getSingleton<ActiveCameraViewStateComponent>();
            const bool  isolated = world.hasAny<EngineToolWorkspaceComponent>() &&
                                   world.getSingleton<EngineToolWorkspaceComponent>().isolated;
            if (view.valid && world.hasComponent<CameraDescriptionComponent>(view.activeCamera) &&
                (isolated ||
                 (world.hasAny<EngineToolCameraStateComponent>() &&
                  world.getSingleton<EngineToolCameraStateComponent>().toolCameraEntity == view.activeCamera)))
                rendering::setHeightClip(
                    world, view.activeCamera, (lower || upper) ? std::optional{interval()} : std::nullopt);
        }
    }
    void ViewportSlice::command(const ToolCommand& input)
    {
        auto next = *this;
        if (input.value == "slice.context")
        {
            keepBelow = input.boolValue;
            return;
        }
        next.follow = false;
        if (input.value == "slice.reset")
            next = {};
        else if (input.value == "slice.follow")
            next.follow = input.boolValue;
        else if (input.value == "slice.lower")
            next.lower = input.boolValue;
        else if (input.value == "slice.upper")
            next.upper = input.boolValue;
        else if (input.value == "slice.bottom")
        {
            next.lower  = true;
            next.bottom = input.floatValue;
        }
        else if (input.value == "slice.top")
        {
            next.upper = true;
            next.top   = input.floatValue;
        }
        if (next.upper && next.lower && !(next.top > next.bottom))
            throw std::invalid_argument("Upper cut must be above lower cut");
        *this = next;
    }
    void ViewportSlice::update(const WorkingPlanes& planes)
    {
        if (!follow)
            return;
        const auto* plane = planes.active();
        lower = upper = plane && plane->heightRange.has_value();
        if (!lower)
            return;
        const auto  range = *plane->heightRange;
        const float y     = planes.frame[3].y;
        const float a     = y + planes.frame[1].y * (range.x - plane->origin.y);
        const float b     = y + planes.frame[1].y * (range.y - plane->origin.y);
        bottom            = glm::min(a, b);
        top               = glm::max(a, b);
        lower             = !keepBelow;
        if (top - bottom < .001f)
            lower = upper = false;
    }
    glm::vec2 ViewportSlice::interval() const
    {
        return {lower ? bottom : -1.e30f, upper ? top : 1.e30f};
    }
    void ViewportSlice::describe(ToolShellView& view) const
    {
        auto& section = view.propertySections.emplace_back();
        section.title = "Height slice";
        auto& options = section.properties;
        options.push_back(boolProperty("slice.follow", "Follow plane", follow));
        if (follow)
            options.push_back(boolProperty("slice.context", "Keep below", keepBelow));
        options.push_back(boolProperty("slice.upper", "Upper cut", upper));
        options.push_back(floatProperty("slice.top", "Upper Y", top, -10000, 10000, .25f));
        options.push_back(boolProperty("slice.lower", "Lower cut", lower));
        options.push_back(floatProperty("slice.bottom", "Lower Y", bottom, -10000, 10000, .25f));
        for (const bool reset : {false, true})
        {
            auto& row       = options.emplace_back();
            row.id          = reset ? "slice.reset" : "slice.frame";
            row.displayName = "Slice";
            row.textValue   = reset ? "Reset" : "Frame slice";
            row.kind        = ToolPropertyKind::Action;
        }
        for (auto& row : options)
            row.command.type = ToolCommandType::EditViewport;
    }
} // namespace gts::tools
