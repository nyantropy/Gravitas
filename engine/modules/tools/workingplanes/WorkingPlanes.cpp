#include "WorkingPlanes.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_set>
#include "ToolPane.h"
#include "ToolPropertyTypes.h"
#include "EngineToolCameraStateComponent.h"
#include "EngineToolViewportCameraControl.h"
#include "EngineToolWorkspaceComponent.h"
#include "TransformDirtyHelpers.h"
#include "TransformComponent.h"
#include "CameraDescriptionComponent.h"
#include "BoundsComponent.h"
#include "DebugDrawPrimitives.h"
#include "ECSWorld.h"
namespace gts::tools
{
    std::optional<glm::vec2> WorkingPlanes::coordinates(const EngineToolPickRay& ray) const
    {
        const auto              inverse = glm::inverse(frame);
        const EngineToolPickRay local{glm::vec3(inverse * glm::vec4(ray.origin, 1)),
                                      glm::vec3(inverse * glm::vec4(ray.direction, 0))};
        const auto              position = intersectRayPlane(local, {}, {0, 1, 0});
        if (!position)
            return std::nullopt;
        return glm::vec2(position->x, position->z);
    }
    glm::vec3 WorkingPlanes::point(glm::vec2 uv) const
    {
        return glm::vec3(frame * glm::vec4(uv.x, 0, uv.y, 1));
    }
    std::optional<EngineToolHit> WorkingPlanes::hit(const EngineToolPickRay& ray) const
    {
        const auto uv = coordinates(ray);
        if (!uv)
            return std::nullopt;
        return EngineToolHit{INVALID_ENTITY,
                             INVALID_ENTITY,
                             glm::distance(point(*uv), ray.origin),
                             glm::normalize(glm::cross(glm::vec3(frame[2]), glm::vec3(frame[0])))};
    }
    const WorkingPlane* WorkingPlanes::active() const
    {
        const auto found = std::ranges::find(choices, selected, &WorkingPlane::key);
        return found == choices.end() ? nullptr : &*found;
    }
    void
    WorkingPlanes::refresh(const ViewportEditing& host, const scene::Composition& content, const glm::mat4& placement)
    {
        if (choices.empty())
        {
            WorkingPlane manual;
            manual.key      = "@manual";
            manual.label    = "Manual height";
            choices.push_back(manual);
            if (host.planes)
            {
                std::unordered_set<std::string> keys{manual.key};
                for (auto& plane : host.planes(content))
                {
                    if (plane.key.empty() || plane.label.empty() || !keys.insert(plane.key).second ||
                        !(std::abs(glm::length(plane.u) - 1) < .001f && std::abs(glm::length(plane.v) - 1) < .001f &&
                          std::abs(glm::dot(plane.u, plane.v)) < .001f && plane.halfExtent.x > 0 &&
                          plane.halfExtent.y > 0) ||
                        (plane.heightRange && !(plane.heightRange->x < plane.heightRange->y)))
                        throw std::invalid_argument("Invalid working plane " + plane.key);
                    choices.push_back(std::move(plane));
                }
            }
        }
        choices.front().origin.y = manualHeight;
        const auto* plane        = active();
        if (!plane)
        {
            selected.clear();
            return;
        }
        frame = placement * glm::mat4(glm::vec4(plane->u, 0),
                                      glm::vec4(glm::cross(plane->v, plane->u), 0),
                                      glm::vec4(plane->v, 0),
                                      glm::vec4(plane->origin, 1));
        if (!(std::abs(glm::determinant(frame)) > 1.e-9f))
        {
            selected.clear();
            throw std::invalid_argument("Invalid working plane transform");
        }
    }
} // namespace gts::tools

namespace gts::tools
{
    void
    WorkingPlanes::frameView(ECSWorld& world, EngineToolOrbitCameraState& orbit, glm::vec3 centre, float radius) const
    {
        const float distance = std::max(2.f, radius * 2.35f);
        if (world.hasAny<EngineToolWorkspaceComponent>() && world.getSingleton<EngineToolWorkspaceComponent>().isolated)
        {
            orbit.target   = centre;
            orbit.distance = distance;
            return;
        }
        if (!world.hasAny<EngineToolCameraStateComponent>())
            return;
        const auto camera = world.getSingleton<EngineToolCameraStateComponent>().toolCameraEntity;
        if (!world.hasComponent<CameraDescriptionComponent>(camera))
            return;
        auto&      desc      = world.getComponent<CameraDescriptionComponent>(camera);
        const auto direction = glm::normalize(desc.target - world.getComponent<TransformComponent>(camera).position);
        transform::setLocalPosition(world, camera, centre - direction * distance);
        desc.target = centre;
    }
    void WorkingPlanes::execute(const ToolCommand& cmd)
    {
        if (cmd.value == "plane.height")
        {
            manualHeight = cmd.floatValue;
            return;
        }
        if (cmd.value == "plane.reset" || (cmd.value == "plane.choose" && cmd.uintValue == 0))
        {
            selected.clear();
            manualHeight = 0;
            return;
        }
        if (cmd.value == "plane.choose")
        {
            selected = choices.at(cmd.uintValue - 1).key;
            return;
        }
        if (choices.empty())
            return;
        const auto* current = active();
        const int   count   = static_cast<int>(choices.size());
        const int   i       = current ? int(current - choices.data()) : 0;
        selected            = choices[(i + count + (cmd.value == "plane.previous" ? -1 : 1)) % count].key;
    }
    void WorkingPlanes::describe(ECSWorld& world, ToolShellView& view) const
    {
        auto& section    = view.propertySections.emplace_back();
        section.title    = "Working plane";
        auto& options    = section.properties;
        auto& menu       = options.emplace_back();
        menu.id          = "plane.choose";
        menu.displayName = "Placement";
        menu.kind        = ToolPropertyKind::Enum;
        menu.enumValues.push_back({0, "Surface"});
        for (uint32_t i = 0; i < choices.size(); ++i)
        {
            menu.enumValues.push_back({i + 1, choices[i].label});
            if (choices[i].key == selected)
                menu.uintValue = i + 1;
        }
        if (selected == "@manual")
            options.push_back(floatProperty("plane.height", "Local Y", manualHeight, -10000, 10000, .25f));
        for (const auto& [key, label] : std::initializer_list<std::pair<const char*, const char*>>{
                 {"previous", "Previous"}, {"next", "Next"}, {"frame", "Frame plane"}, {"reset", "Reset"}})
        {
            auto& row       = options.emplace_back();
            row.id          = std::string("plane.") + key;
            row.displayName = "Plane";
            row.kind        = ToolPropertyKind::Action;
            row.textValue   = label;
        }
        for (auto& row : options)
            row.command.type = ToolCommandType::EditViewport;
        if (const auto* plane = active())
        {
            const auto h = plane->halfExtent;
            using debugdraw::DebugDrawColor;
            debugdraw::bounds(world, frame, {{-h.x, -.008f, -h.y}, {h.x, .008f, h.y}}, DebugDrawColor::Cyan, .023f);
            debugdraw::line(world, point({}), point({1, 0}), DebugDrawColor::Orange, .05f);
            debugdraw::line(world, point({}), point({0, 1}), DebugDrawColor::Yellow, .05f);
        }
    }
} // namespace gts::tools
