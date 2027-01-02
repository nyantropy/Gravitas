#include "WaterEditor.h"
#include "ToolPropertyTypes.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
namespace gts::tools
{
    namespace
    {
        std::vector<std::string> references(const assets::AssetCatalog& catalog, bool spray)
        {
            std::vector<std::string> ids;
            if (spray)
                ids.emplace_back();
            for (const auto& [key, entry] : catalog.entries())
                if (spray ? key.kind == assets::AssetKind::Particle
                          : key.kind == assets::AssetKind::Texture && entry.textureRole == "normal")
                    ids.push_back(key.id);
            return ids;
        }
    } // namespace

    void WaterEditor::describe(const scene::Water&               water,
                               const assets::AssetCatalog&       catalog,
                               std::vector<ToolPropertySection>& sections) const
    {
        auto&      shape  = sections.back();
        auto&      fields = shape.properties;
        const auto menu   = [&](ToolPropertySection& section,
                                const std::string&   id,
                                const std::string&   label,
                                uint32_t             selected) -> ToolPropertyDescriptor&
        {
            auto& field       = section.properties.emplace_back();
            field.id          = id;
            field.kind        = ToolPropertyKind::Enum;
            field.displayName = label;
            field.uintValue   = selected;
            return field;
        };
        const auto action = [&](std::string id, std::string label)
        {
            auto& field         = fields.emplace_back();
            field.id            = id;
            field.kind          = ToolPropertyKind::Action;
            field.textValue     = label;
            field.displayName   = "Shape";
            field.command.type  = ToolCommandType::EditSource;
            field.command.value = id;
        };
        const auto reference = [&](ToolPropertySection& section, const std::string& id, bool spray)
        {
            auto& field = menu(section, spray ? "sprayId" : "flowMap", spray ? "Spray effect" : "Flow texture", 0);
            for (const auto& key : references(catalog, spray))
            {
                const auto kind = spray ? assets::AssetKind::Particle : assets::AssetKind::Texture;
                const auto i    = uint32_t(field.enumValues.size());
                field.enumValues.push_back({i, key.empty() ? "None" : catalog.resolve({kind, key}).displayName});
                if (key == id)
                    field.uintValue = i;
            }
        };
        const auto position = [&](std::string key, glm::vec3 value)
        {
            for (int i = 0; i < 3; ++i)
            {
                const auto id = key + "XYZ"[i];
                fields.push_back(floatProperty(id, key + " " + "XYZ"[i], value[i], -4096, 4096, .05f));
                fields.back().command.index = i;
            }
        };
        auto& mode = menu(shape, "water.tool", "Viewport", uint32_t(tool)).enumValues;
        mode.push_back({0, "Select"});
        if (const auto* mask = std::get_if<scene::PaintedWater>(&water.shape))
        {
            shape.title = "Water Surface";
            mode.push_back({uint32_t(Tool::Paint), "Paint"});
            mode.push_back({uint32_t(Tool::Erase), "Erase"});
            fields.push_back(uintProperty("water.radius", "Radius (cells)", radius, 0, 64, 1));
            action("fill", "Fill mask");
            for (int i = 0; i < 2; ++i)
            {
                const std::string axis = i ? "Z" : "X";
                fields.push_back(uintProperty("cells" + axis, "Cells " + axis, mask->size[i], 1, 1024, 1));
                fields.push_back(
                    floatProperty("spacing" + axis, "Spacing " + axis, mask->spacing[i], .001f, 128, .05f));
                fields.push_back(floatProperty("origin" + axis, "Origin " + axis, mask->origin[i], -4096, 4096, .05f));
            }
            fields.push_back(floatProperty("uvScale", "UV scale", mask->uvScale, .001f, 100, .01f));
            fields.push_back(boolProperty("swapUV", "Swap UV", mask->swapUV));
        }
        else if (const auto* course = std::get_if<scene::Watercourse>(&water.shape))
        {
            shape.title = "Watercourse";
            mode.push_back({uint32_t(Tool::Draw), "Draw stream"});
            mode.push_back({uint32_t(Tool::Move), "Move point"});
            const auto selected = std::min(point, uint32_t(course->points.size() - 1));
            auto&      points   = menu(shape, "water.point", "Point", selected).enumValues;
            for (uint32_t i = 0; i < course->points.size(); ++i)
                points.push_back({i, std::to_string(i + 1)});
            const auto& p = course->points[selected];
            position("Point", p.position);
            fields.push_back(floatProperty("width", "Width", p.width, .001f, 256, .05f));
            action("append", "Add point");
            action("insert", "Insert after");
            action("remove", "Delete point");
            action("reverse", "Reverse flow");
        }
        else
        {
            const auto& f = std::get<scene::Waterfall>(water.shape);
            shape.title   = "Waterfall";
            mode.push_back({uint32_t(Tool::Drop), "Lip to landing"});
            mode.push_back({uint32_t(Tool::Lip), "Move lip"});
            mode.push_back({uint32_t(Tool::Landing), "Move landing"});
            position("Lip", f.lip);
            position("Landing", f.landing);
            fields.push_back(floatProperty("width", "Lip width", f.width, .001f, 256, .05f));
            fields.push_back(floatProperty("landingWidth", "End width", f.landingWidth, .001f, 256, .05f));
            fields.push_back(floatProperty(
                "angle", "Width angle", glm::degrees(std::atan2(f.direction.x, f.direction.y)), -180, 180, 1));
            fields.push_back(floatProperty("arc", "Arc", f.arc, 0, 1, .05f));
            fields.push_back(floatProperty("breakup", "Breakup", f.breakup, 0, 2, .05f));
            fields.push_back(floatProperty("fan", "Foam fan", f.fan, 0, 4, .05f));
            reference(shape, f.sprayId, true);
            fields.push_back(floatProperty("spray", "Spray intensity", f.spray, 0, 100, .1f));
        }

        auto& look       = sections.emplace_back();
        look.title       = "Water appearance";
        look.collapseKey = "water.appearance";
        const auto& a    = water.appearance;
        const auto& s    = a.shading;
        reference(look, a.textureId, false);
        auto& options = look.properties;
        for (int i = 0; i < 4; ++i)
        {
            options.push_back(colorProperty("tint" + std::to_string(i), i, a.tint[i]));
            options.back().command.index = i;
        }
        options.push_back(floatProperty("flowU", "Flow U", s.flowVelocity.x, -20, 20, .01f));
        options.push_back(floatProperty("flowV", "Flow V", s.flowVelocity.y, -20, 20, .01f));
        options.push_back(floatProperty("displacement", "Displacement", s.displacement, 0, 10, .005f));
        options.push_back(floatProperty("turbulence", "Turbulence", s.turbulence, 0, 1, .01f));
        options.push_back(floatProperty("absorption", "Absorption", s.absorption, 0, 100, .01f));
        options.push_back(floatProperty("refraction", "Refraction", s.refraction, 0, .1f, .001f));
        options.push_back(floatProperty("foam", "Foam", s.foam, 0, 1, .01f));
        auto& deep       = sections.emplace_back();
        deep.title       = "Deep color";
        deep.collapseKey = "water.deep";
        for (int i = 0; i < 3; ++i)
        {
            deep.properties.push_back(colorProperty("deep" + std::to_string(i), i, s.deepColor[i]));
            deep.properties.back().command.index = i;
        }
    }

    bool WaterEditor::configure(const ToolCommand& cmd)
    {
        if (cmd.value == "water.tool")
            tool = static_cast<Tool>(cmd.uintValue);
        else if (cmd.value == "water.radius")
            radius = cmd.uintValue;
        else if (cmd.value == "water.point")
            point = cmd.uintValue;
        else
            return false;
        return true;
    }

    void WaterEditor::edit(scene::Water& water, const assets::AssetCatalog& catalog, const ToolCommand& cmd) const
    {
        auto&       a     = water.appearance;
        auto&       s     = a.shading;
        const auto& key   = cmd.value;
        const auto  value = cmd.floatValue;
        if (key == "flowMap")
            a.textureId = references(catalog, false).at(cmd.uintValue);
        else if (key.starts_with("tint") && cmd.index < 4)
            a.tint[cmd.index] = value;
        else if (key.starts_with("deep") && cmd.index < 3)
            s.deepColor[cmd.index] = value;
        else if (key == "flowU")
            s.flowVelocity.x = value;
        else if (key == "flowV")
            s.flowVelocity.y = value;
        else if (key == "displacement")
            s.displacement = value;
        else if (key == "turbulence")
            s.turbulence = value;
        else if (key == "absorption")
            s.absorption = value;
        else if (key == "refraction")
            s.refraction = value;
        else if (key == "foam")
            s.foam = value;
        else if (auto* mask = std::get_if<scene::PaintedWater>(&water.shape))
        {
            const int axis = key.ends_with("Z") ? 1 : 0;
            if (key == "fill")
                mask->fill();
            else if (key.starts_with("cells"))
            {
                mask->size[axis] = int(cmd.uintValue);
                std::erase_if(mask->runs,
                              [&](auto& run)
                              {
                                  run.count = std::min(run.count, mask->size.x - run.x);
                                  return run.count <= 0 || run.z >= mask->size.y;
                              });
            }
            else if (key.starts_with("spacing"))
                mask->spacing[axis] = value;
            else if (key.starts_with("origin"))
                mask->origin[axis] = value;
            else if (key == "swapUV")
                mask->swapUV = cmd.boolValue;
            else if (key == "uvScale")
                mask->uvScale = value;
            else
                throw std::invalid_argument("Unknown surface property");
        }
        else if (auto* course = std::get_if<scene::Watercourse>(&water.shape))
        {
            auto&      points = course->points;
            const auto i      = std::min(size_t(point), points.size() - 1);
            if (key == "width")
                points[i].width = value;
            else if (key.starts_with("Point") && cmd.index < 3)
                points[i].position[cmd.index] = value;
            else if (key == "remove")
                points.erase(points.begin() + i);
            else if (key == "reverse")
                std::ranges::reverse(points);
            else if (key == "insert" && i + 1 < points.size())
                points.insert(points.begin() + i + 1,
                              scene::BankPoint{(points[i].position + points[i + 1].position) * .5f,
                                               (points[i].width + points[i + 1].width) * .5f});
            else if (key == "append" || key == "insert")
                points.push_back(
                    {2.f * points.back().position - points[points.size() - 2].position, points.back().width});
            else
                throw std::invalid_argument("Unknown watercourse property");
        }
        else
        {
            auto& f = std::get<scene::Waterfall>(water.shape);
            if (key.starts_with("Lip") && cmd.index < 3)
                f.lip[cmd.index] = value;
            else if (key.starts_with("Landing") && cmd.index < 3)
                f.landing[cmd.index] = value;
            else if (key == "width")
                f.width = value;
            else if (key == "landingWidth")
                f.landingWidth = value;
            else if (key == "angle")
                f.direction = {std::sin(glm::radians(value)), std::cos(glm::radians(value))};
            else if (key == "arc")
                f.arc = value;
            else if (key == "breakup")
                f.breakup = value;
            else if (key == "fan")
                f.fan = value;
            else if (key == "sprayId")
                f.sprayId = references(catalog, true).at(cmd.uintValue);
            else if (key == "spray")
                f.spray = value;
            else
                throw std::invalid_argument("Unknown waterfall property");
        }
    }
} // namespace gts::tools
