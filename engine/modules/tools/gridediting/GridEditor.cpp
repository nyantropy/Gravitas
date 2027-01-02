#include "GridEditor.h"
#include "WorkingPlanes.h"
#include "ToolPropertyTypes.h"
#include "ToolPane.h"
#include <stdexcept>
#include <algorithm>
namespace gts::tools
{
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
