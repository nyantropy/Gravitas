#include "EngineToolInputCaptureComponent.h"
#include <cmath>
#include "ActiveCameraViewStateComponent.h"
#include <gtx/intersect.hpp>
#include <limits>
#include <utility>
#include "ECSWorld.h"
#include "SliceRay.h"
#include "GridEditor.h"
#include "WorkingPlanes.h"
#include "ToolPropertyTypes.h"
#include "ToolPane.h"
#include <stdexcept>
#include <algorithm>
namespace gts::tools
{
    void GridEditor::invalidate()
    {
        cancel();
        surface.reset();
        proposedSurface.reset();
        proposalChanged |= proposed.has_value();
        proposed.reset();
        shown.reset();
    }

    const scene::Composition* GridEditor::proposal() const
    {
        return proposed ? &*proposed : nullptr;
    }
    const std::string& GridEditor::message() const
    {
        return profile;
    }

    std::optional<scene::Composition> GridEditor::preview(ECSWorld&                 world,
                                                          const WorkingPlanes&      planes,
                                                          const ViewportEditing&    host,
                                                          const scene::Composition& content,
                                                          const glm::mat4&          frame,
                                                          const std::string&        selection,
                                                          GridDisplay&              display)
    {
        if (!grid || (selection.empty() && !painting()))
        {
            display.clear(world);
            invalidate();
            return std::nullopt;
        }
        if (!surface || focus != selection || placement != frame)
        {
            invalidate();
            placement = frame;
            focus     = selection;
            surface   = host.overlay ? host.overlay(content, *planes.active(), focus, nullptr, nullptr) : GridOverlay{};
            display.draw(world, *surface, placement);
            shown.reset();
        }
        auto& input  = world.getSingleton<EngineToolInputCaptureComponent>();
        bool  commit = false;
        if (painting() && input.pointerOverViewport && !input.worldConsumed &&
            world.hasAny<ActiveCameraViewStateComponent>())
        {
            input.worldConsumed = true;
            const auto& camera  = world.getSingleton<ActiveCameraViewStateComponent>();
            const auto  ray =
                camera.valid ? buildToolPickRay(camera, input.viewportPointerX, input.viewportPointerY) : std::nullopt;
            auto hover = ray ? cell(world, planes, *ray) : std::nullopt;
            commit     = sample(input, hover);
        }
        else
            cancel();
        if (stroke.cells.empty())
        {
            profile.clear();
            if (shown)
                display.draw(world, *surface, placement);
            shown.reset();
            proposalChanged |= proposed.has_value();
            proposed.reset();
            return std::nullopt;
        }
        if (!shown || shown->operation != stroke.operation || shown->value != stroke.value ||
            shown->start != stroke.start || shown->end != stroke.end || shown->cells != stroke.cells ||
            shownDrag != dragging)
        {
            proposalChanged |= dragging || proposed.has_value();
            proposed            = content;
            const auto feedback = host.paint(content, stroke, &*proposed);
            profile             = feedback.message;
            branch              = feedback.branch;
            if (!feedback.changed)
                proposed.reset();
            if (host.overlay)
            {
                auto overlay = host.overlay(content, *planes.active(), focus, &stroke, proposal());
                display.draw(world, overlay, placement);
                proposedSurface.reset();
                if (dragging && proposed)
                    proposedSurface.emplace(std::move(overlay));
            }
            shown     = stroke;
            shownDrag = dragging;
            if (!dragging)
                proposed.reset();
        }
        if (!commit)
            return std::nullopt;
        dragging = false;
        stroke   = {};
        visited.clear();
        return std::exchange(proposed, std::nullopt);
    }
    void GridEditor::cancel()
    {
        proposedSurface.reset();
        stroke = {};
        visited.clear();
        dragging = false;
    }
    bool GridEditor::sample(const EngineToolInputCaptureComponent& input, std::optional<glm::ivec2> hover)
    {
        if (!hover || input.cancel || input.toolUiPressed || input.pointerOverToolUi || input.orbitDown ||
            input.panDown || (dragging && !input.primaryDown && !input.primaryReleased))
        {
            cancel();
            return false;
        }
        const auto& tool = grid->operations.at(brush - 1);
        if (!dragging || input.primaryPressed)
        {
            cancel();
            dragging         = input.primaryPressed;
            stroke.grid      = grid->key;
            stroke.operation = tool.key;
            stroke.value     = parameter;
            stroke.start = stroke.end = *hover;
        }
        const auto last = stroke.end;
        stroke.end      = *hover;
        if (tool.gesture == GridGesture::Rectangle)
        {
            stroke.cells.clear();
            const auto low = glm::min(stroke.start, *hover), high = glm::max(stroke.start, *hover);
            for (int y = low.y; y <= high.y; ++y)
                for (int x = low.x; x <= high.x; ++x)
                    stroke.cells.emplace_back(x, y);
        }
        else
        {
            auto from = last;
            if (tool.gesture == GridGesture::Segment)
            {
                stroke.cells.clear();
                visited.clear();
                from = stroke.start;
            }
            const auto delta = *hover - from;
            const int  count = std::max(std::abs(delta.x), std::abs(delta.y));
            for (int i = 0; i <= count; ++i)
            {
                const auto address = from + glm::ivec2(glm::round(glm::vec2(delta) * (float(i) / std::max(count, 1))));
                if (visited.insert(size_t(address.y) * grid->size.x + address.x).second)
                    stroke.cells.push_back(address);
            }
        }
        return dragging && input.primaryReleased;
    }
    bool GridEditor::painting() const
    {
        return grid && brush != 0;
    }
    void GridEditor::bind(const ViewportEditing& host, const scene::Composition& document, const WorkingPlanes& planes)
    {
        auto next = host.grid && host.paint && planes.active() ? host.grid(document, *planes.active()) : std::nullopt;
        if (next && (next->key.empty() || glm::any(glm::lessThanEqual(next->size, glm::ivec2(0))) ||
                     !(next->spacing.x > 0 && next->spacing.y > 0)))
            throw std::invalid_argument("Invalid grid dimensions");
        if (!grid || !next || grid->key != next->key || next->operations.size() < brush ||
            (brush && next->operations.at(brush - 1).key != grid->operations.at(brush - 1).key))
        {
            invalidate();
            brush = 0;
            profile.clear();
        }
        grid = std::move(next);
    }
    void GridEditor::command(const ToolCommand& input)
    {
        if (!grid)
            return;
        if (input.value == "grid.operation")
        {
            if (input.uintValue > grid->operations.size())
                return;
            brush     = input.uintValue;
            parameter = brush ? grid->operations.at(brush - 1).initial : 0;
            profile.clear();
        }
        else if (painting())
        {
            const auto& tool = grid->operations.at(brush - 1);
            parameter        = std::clamp(input.intValue, tool.minimum, tool.maximum);
        }
    }
    void GridEditor::describe(ToolShellView& view) const
    {
        if (!grid)
            return;
        auto& section     = view.propertySections.emplace_back();
        section.title     = "Grid";
        auto& options     = section.properties;
        auto& menu        = options.emplace_back();
        menu.id           = "grid.operation";
        menu.kind         = ToolPropertyKind::Enum;
        menu.displayName  = "Brush";
        menu.command.type = ToolCommandType::EditViewport;
        menu.uintValue    = brush;
        menu.enumValues.push_back({0, "Off"});
        for (uint32_t i = 0; i < grid->operations.size(); ++i)
            menu.enumValues.push_back({i + 1, grid->operations[i].label});
        if (!painting())
            return;
        const auto& tool = grid->operations.at(brush - 1);
        if (!tool.parameter.empty())
        {
            auto& row        = options.emplace_back();
            row.id           = "grid.value";
            row.kind         = ToolPropertyKind::Int;
            row.displayName  = tool.parameter;
            row.intValue     = parameter;
            row.minInt       = tool.minimum;
            row.maxInt       = tool.maximum;
            row.command.type = ToolCommandType::EditViewport;
        }
        if (!profile.empty())
            options.push_back(readOnlyProperty("grid.profile", "Preview", profile));
    }
    std::optional<glm::ivec2>
    GridEditor::cell(ECSWorld& world, const WorkingPlanes& planes, const EngineToolPickRay& ray) const
    {
        const auto                inverse   = glm::inverse(placement);
        const auto                eye       = glm::vec3(inverse * glm::vec4(ray.origin, 1));
        const auto                direction = glm::vec3(inverse * glm::vec4(ray.direction, 0));
        float                     distance  = std::numeric_limits<float>::max();
        std::optional<glm::ivec2> result;
        const auto                uv = planes.coordinates(ray);
        const auto  index     = uv ? glm::ivec2(glm::floor((*uv - grid->origin) / grid->spacing)) : glm::ivec2(-1);
        bool        occupied  = false;
        bool        hit       = false;
        const auto& displayed = proposedSurface ? *proposedSurface : *surface;
        for (const auto& triangle : displayed.triangles)
        {
            occupied |= triangle.cell == index;
            const auto& v = displayed.vertices;
            const auto  i = triangle.indices;
            glm::vec2   barycentric;
            float       t;
            if (!glm::intersectRayTriangle(
                    eye, direction, v.at(i.x).position, v.at(i.y).position, v.at(i.z).position, barycentric, t) ||
                t < 0 || t >= distance || !insideSlice(world, ray.origin.y + ray.direction.y * t))
                continue;
            hit      = true;
            result   = triangle.cell;
            distance = t;
        }
        if (hit && (result || !uv || distance <= glm::distance(ray.origin, planes.point(*uv))))
            return result && !proceduralDistance(world, ray, distance - .002f) ? result : std::nullopt;
        if (!uv || occupied || !insideSlice(world, planes.point(*uv).y) ||
            glm::any(glm::lessThan(index, glm::ivec2(0))) || glm::any(glm::greaterThanEqual(index, grid->size)))
            return std::nullopt;
        if (proceduralDistance(world, ray, glm::distance(ray.origin, planes.point(*uv)) - .002f))
            return std::nullopt;
        return index;
    }
} // namespace gts::tools
