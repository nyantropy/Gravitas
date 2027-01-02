#include "EngineToolInputCaptureComponent.h"
#include <cmath>
#include "ActiveCameraViewStateComponent.h"
#include "DebugDrawPrimitives.h"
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
    std::optional<GridStroke> GridEditor::preview(ECSWorld&                 world,
                                                  const WorkingPlanes&      planes,
                                                  const ViewportEditing&    host,
                                                  const scene::Composition& content,
                                                  const glm::mat4&          frame)
    {
        auto& input = world.getSingleton<EngineToolInputCaptureComponent>();
        if (!input.pointerOverViewport || input.worldConsumed || !world.hasAny<ActiveCameraViewStateComponent>())
        {
            cancel();
            return std::nullopt;
        }
        input.worldConsumed = true;
        const auto& camera  = world.getSingleton<ActiveCameraViewStateComponent>();
        const auto  ray =
            camera.valid ? buildToolPickRay(camera, input.viewportPointerX, input.viewportPointerY) : std::nullopt;
        auto hover = ray ? cell(planes, *ray) : std::nullopt;
        if (hover && !insideSlice(world, planes.point(grid->origin + grid->spacing * (glm::vec2(*hover) + .5f)).y))
            hover.reset();
        const bool commit = sample(input, hover);
        if (stroke.cells.empty())
            return std::nullopt;
        const auto feedback = host.paint(content, stroke, nullptr);
        profile             = feedback.message;
        using debugdraw::DebugDrawColor;
        for (const auto& line : feedback.lines)
            debugdraw::line(world,
                            glm::vec3(frame * glm::vec4(line.from, 1)),
                            glm::vec3(frame * glm::vec4(line.to, 1)),
                            line.warning ? DebugDrawColor::Orange : DebugDrawColor::Cyan,
                            .028f);
        if (!commit)
            return std::nullopt;
        auto finished = std::move(stroke);
        dragging      = false;
        visited.clear();
        if (!feedback.changed)
            return std::nullopt;
        return finished;
    }
    void GridEditor::cancel()
    {
        stroke = {};
        visited.clear();
        dragging = false;
        profile.clear();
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
            cancel();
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
    std::optional<glm::ivec2> GridEditor::cell(const WorkingPlanes& planes, const EngineToolPickRay& ray) const
    {
        const auto uv = planes.coordinates(ray);
        if (!uv || !grid)
            return std::nullopt;
        const auto index = glm::floor((*uv - grid->origin) / grid->spacing);
        if (glm::any(glm::lessThan(index, glm::vec2(0))) ||
            glm::any(glm::greaterThanEqual(index, glm::vec2(grid->size))))
            return std::nullopt;
        return glm::ivec2(index);
    }
} // namespace gts::tools
