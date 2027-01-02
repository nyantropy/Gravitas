#include "WaterEditor.h"
#include "ActiveCameraViewStateComponent.h"
#include "DebugDrawPrimitives.h"
#include "ECSWorld.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolRaycast.h"
#include "SliceRay.h"
#include "TransformHierarchyHelpers.h"
#include "TransformComponent.h"
#include "WorkingPlanes.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <limits>
namespace gts::tools
{
    void WaterEditor::cancel(ECSWorld& world, const assets::AssetCatalog& catalog)
    {
        if (changed && original && world.hasComponent<TransformComponent>(owner))
            original->apply(world, owner, catalog);
        working.reset();
        original.reset();
        last.reset();
        owner   = INVALID_ENTITY;
        changed = false;
    }

    std::optional<scene::Water> WaterEditor::gesture(ECSWorld&                   world,
                                                     Entity                      entity,
                                                     const scene::Water&         source,
                                                     const assets::AssetCatalog& catalog,
                                                     const WorkingPlanes&        planes)
    {
        using debugdraw::DebugDrawColor;
        const auto frame    = transform::resolvedWorldMatrix(world, entity);
        const auto position = [&](glm::vec3 local)
        {
            return glm::vec3(frame * glm::vec4(local, 1));
        };
        const auto handle = [&](glm::vec3 center, DebugDrawColor color)
        {
            if (!insideSlice(world, center.y))
                return;
            for (const auto axis : {glm::vec3(.14f, 0, 0), glm::vec3(0, .14f, 0), glm::vec3(0, 0, .14f)})
                debugdraw::line(world, center - axis, center + axis, color, .023f);
        };
        const auto& shape = working ? working->shape : source.shape;
        if (const auto* course = std::get_if<scene::Watercourse>(&shape))
        {
            for (size_t i = 0; i < course->points.size(); ++i)
            {
                const auto p = position(course->points[i].position);
                handle(p, i == point ? DebugDrawColor::Yellow : DebugDrawColor::Cyan);
                if (!i)
                    continue;
                const auto from = position(course->points[i - 1].position);
                const auto axis = glm::normalize(p - from);
                const auto side = glm::cross(axis, glm::vec3(0, 1, 0));
                debugdraw::line(world, from, p, DebugDrawColor::Cyan, .014f);
                for (float sign : {-1.f, 1.f})
                    debugdraw::line(world, p, p - axis * .22f + side * (sign * .11f), DebugDrawColor::Cyan, .022f);
            }
        }
        else if (const auto* fall = std::get_if<scene::Waterfall>(&shape))
        {
            handle(position(fall->lip), DebugDrawColor::Yellow);
            handle(position(fall->landing), DebugDrawColor::Cyan);
            debugdraw::line(world, position(fall->lip), position(fall->landing), DebugDrawColor::Cyan, .014f);
        }
        if (tool == Tool::Off || !world.hasAny<ActiveCameraViewStateComponent>())
            return std::nullopt;
        auto& input = world.getSingleton<EngineToolInputCaptureComponent>();
        if (input.worldConsumed || input.cancel || input.pointerOverToolUi || input.toolUiPressed ||
            !input.pointerOverViewport || input.orbitDown || input.panDown ||
            (working && !input.primaryDown && !input.primaryReleased))
        {
            cancel(world, catalog);
            return std::nullopt;
        }
        input.worldConsumed = true;
        const auto& camera  = world.getSingleton<ActiveCameraViewStateComponent>();
        const auto  ray =
            camera.valid ? buildToolPickRay(camera, input.viewportPointerX, input.viewportPointerY) : std::nullopt;
        const auto               inverse = glm::inverse(frame);
        std::optional<glm::vec3> target;
        if (ray)
        {
            if (!std::holds_alternative<scene::PaintedWater>(shape))
            {
                const auto hit =
                    planes.active() ? planes.hit(*ray) : pickToolEntity(world, *ray, INVALID_ENTITY, entity);
                if (hit)
                    target = ray->origin + hit->distance * ray->direction;
                if (!planes.active())
                {
                    const auto limit = hit ? hit->distance : std::numeric_limits<float>::max();
                    if (const auto distance = proceduralDistance(world,*ray,limit))
                        target = ray->origin + *distance * ray->direction;
                }
            }
            if (!target)
            {
                float y = 0;
                if (const auto* fall = std::get_if<scene::Waterfall>(&shape))
                    y = tool == Tool::Landing || (tool == Tool::Drop && working) ? fall->landing.y : fall->lip.y;
                else if (const auto* course = std::get_if<scene::Watercourse>(&shape))
                    y = course->points[std::min(size_t(point), course->points.size() - 1)].position.y;
                target = intersectRayPlane(
                    *ray, position({0, y, 0}), glm::normalize(glm::cross(glm::vec3(frame[2]), glm::vec3(frame[0]))));
            }
        }
        if (!target || !insideSlice(world, target->y))
        {
            if (input.primaryReleased)
                cancel(world, catalog);
            return std::nullopt;
        }
        const auto local = glm::vec3(inverse * glm::vec4(*target, 1));
        handle(*target, DebugDrawColor::Green);
        if (input.primaryPressed)
        {
            owner    = entity;
            original = source;
            working  = source;
            last.reset();
            changed = false;
        }
        if (!working)
            return std::nullopt;
        auto next = *working;
        if (auto* mask = std::get_if<scene::PaintedWater>(&next.shape))
        {
            const auto uv    = (glm::vec2(local.x, local.z) - mask->origin) / mask->spacing;
            const auto cell  = glm::ivec2(glm::floor(glm::clamp(uv, glm::vec2(-65), glm::vec2(mask->size) + 65.f)));
            const auto start = last.value_or(cell);
            const auto delta = cell - start;
            const int  count = std::max(1, std::max(std::abs(delta.x), std::abs(delta.y)));
            for (int i = 1; i <= count; ++i)
                mask->paint(start + glm::ivec2(glm::round(glm::vec2(delta) * (float(i) / count))),
                            int(radius),
                            tool == Tool::Erase);
            last = cell;
        }
        else if (auto* course = std::get_if<scene::Watercourse>(&next.shape))
        {
            auto& points = course->points;
            if (tool == Tool::Move)
                points.at(std::min(size_t(point), points.size() - 1)).position = local;
            else if (input.primaryPressed)
            {
                points  = {{local, points.front().width}};
                working = std::move(next);
                return std::nullopt;
            }
            else if (glm::distance(local, points.back().position) > std::max(.15f, .6f * points.back().width))
                points.push_back({local, points.back().width});
            if (points.size() < 2)
            {
                if (input.primaryReleased)
                    cancel(world, catalog);
                return std::nullopt;
            }
        }
        else
        {
            auto& f = std::get<scene::Waterfall>(next.shape);
            if (tool == Tool::Lip)
                f.lip = local;
            else if (tool == Tool::Drop && input.primaryPressed)
            {
                f.landing += local - f.lip;
                f.lip = local;
            }
            else
            {
                f.landing = local;
                if (tool == Tool::Drop)
                {
                    if (f.landing.y >= f.lip.y - .001f)
                    {
                        const auto& initial = std::get<scene::Waterfall>(source.shape);
                        f.landing.y         = f.lip.y + initial.landing.y - initial.lip.y;
                    }
                    const auto      run = f.landing - f.lip;
                    const glm::vec2 side{run.z, -run.x};
                    if (glm::length(side) > .001f)
                        f.direction = glm::normalize(side);
                }
            }
        }
        if (next.shape != working->shape)
        {
            next.apply(world, entity, catalog);
            working = std::move(next);
            changed = true;
        }
        if (!input.primaryReleased)
            return std::nullopt;
        const bool commit = changed && source.shape != working->shape;
        changed           = false;
        auto result       = std::move(working);
        cancel(world, catalog);
        return commit ? std::move(result) : std::nullopt;
    }
} // namespace gts::tools
