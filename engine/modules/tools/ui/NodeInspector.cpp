#include "NodeInspector.h"
#include "AppearanceInspector.h"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>
#include <variant>

namespace gts::tools
{
    namespace
    {
        void addColor(std::vector<ToolPropertySection>& sections,
                      const glm::vec3&                  color,
                      const std::string&                title = "Color",
                      const std::string&                id    = "color")
        {
            auto& group       = sections.emplace_back();
            group.title       = title;
            group.collapseKey = "prefab." + id;
            for (int i = 0; i < 3; ++i)
            {
                auto channel          = colorProperty(id + std::to_string(i), i, color[i]);
                channel.command.index = i;
                group.properties.push_back(std::move(channel));
            }
        }
    } // namespace

    void NodeInspector::refreshChoices(std::shared_ptr<const ProjectIndex> index)
    {
        if (project == index)
            return;
        project = std::move(index);
        choices = {{0, "Choose..."},
                   {PointLightOption, "Point Light"},
                   {CreateEffectOption, "Particle effect / Create new..."}};
        for (const auto& path : project->effects)
            choices.push_back({static_cast<uint32_t>(choices.size()),
                               "FX  /  " + project->catalog->resolve({assets::AssetKind::Particle, path}).displayName});
    }

    void NodeInspector::describe(const scene::Node&                node,
                                 bool                              canAttach,
                                 const scene::TerrainBrush&        brush,
                                 std::vector<ToolPropertySection>& sections,
                                 std::string&                      collisionNode) const
    {
        const auto first   = sections.size();
        auto&      section = sections.emplace_back();
        auto&      fields  = section.properties;
        section.title      = node.name;
        if (canAttach)
        {
            section.labelWidth = 0.35f;
            ToolPropertyDescriptor selector;
            selector.id          = "attach";
            selector.displayName = "Attach";
            selector.kind        = ToolPropertyKind::Enum;
            selector.enumValues  = choices;
            fields.push_back(std::move(selector));
        }
        if (const auto* part = std::get_if<scene::Visual>(&node.source))
        {
            ToolPropertyDescriptor visual;
            visual.id          = "manifest";
            visual.displayName = "Visual";
            visual.kind        = ToolPropertyKind::Enum;
            const auto& assets = project->entries;
            visual.uintValue   = static_cast<uint32_t>(assets.size());
            for (uint32_t i = 0; i < assets.size(); ++i)
            {
                if (!assets[i].valid || assets[i].texture || assets[i].surface || assets[i].prefab)
                    continue;
                visual.enumValues.push_back({i, assets[i].displayName});
                if (assets[i].manifest.id == part->modelId)
                {
                    visual.uintValue = i;
                    collisionNode    = assets[i].manifest.collisionNode;
                }
            }
            if (visual.uintValue == assets.size())
                visual.enumValues.push_back({visual.uintValue, "Missing visual"});
            const auto selected = visual.uintValue;
            fields.push_back(std::move(visual));
            if (selected < assets.size())
            {
                const auto& choices = assets[selected].manifest.appearances;
                if (!choices.variants.empty() || !part->appearance.empty())
                    fields.push_back(appearanceSelector(choices, part->appearance));
            }
            fields.push_back(boolProperty("unlit", "Unlit", part->unlit));
            addColor(sections, part->tint);
        }
        else if (const auto* water = std::get_if<scene::Water>(&node.source))
            waterEditor.describe(*water, *project->catalog, sections);
        else if (const auto* terrain = std::get_if<scene::Terrain>(&node.source))
        {
            section.title    = "Terrain  /  " + node.name;
            auto& tool       = fields.emplace_back();
            tool.id          = "brush.tool";
            tool.displayName = "Brush";
            tool.kind        = ToolPropertyKind::Enum;
            tool.uintValue   = static_cast<uint32_t>(brush.tool);
            tool.enumValues  = {
                {0, "Off"}, {1, "Raise"}, {2, "Lower"}, {3, "Smooth"}, {4, "Flatten"}, {5, "Restore"}, {6, "Paint"}};
            if (brush.tool != scene::TerrainTool::Off)
            {
                fields.push_back(floatProperty("brush.radius", "Radius (m)", brush.radius, 0.05f, 32, 0.1f));
                fields.push_back(floatProperty("brush.strength", "Strength", brush.strength, 0.01f, 1, 0.05f));
                fields.push_back(floatProperty("brush.falloff", "Falloff", brush.falloff, 0, 1, 0.1f));
                if (brush.tool == scene::TerrainTool::Flatten)
                    fields.push_back(floatProperty("brush.level", "Level (m)", brush.level, -256, 256, 0.05f));
                fields.push_back(floatProperty("brush.border", "Lock rim (m)", brush.border, 0, 128, 0.125f));
            }
            fields.push_back(floatProperty("width", "Width (m)", terrain->size.x, 0.5f, 256, 0.5f));
            fields.push_back(floatProperty("depth", "Depth (m)", terrain->size.y, 0.5f, 256, 0.5f));
            fields.push_back(uintProperty("cellsX", "Cells X", terrain->cells.x, 1, 256, 1));
            fields.push_back(uintProperty("cellsZ", "Cells Z", terrain->cells.y, 1, 256, 1));
            if (brush.tool == scene::TerrainTool::Paint)
                addColor(sections, brush.color, "Paint", "brush.color");
            addColor(sections, terrain->tint, "Tint");
        }
        else if (const auto* light = std::get_if<PointLightComponent>(&node.source))
        {
            section.title = "Point light  /  " + node.name;
            fields.push_back(boolProperty("enabled", "Enabled", light->enabled));
            fields.push_back(floatProperty("range", "Range", light->range, 0, 1000, 0.25f));
            fields.push_back(floatProperty("intensity", "Intensity", light->intensity, 0, 10000, 0.25f));
            fields.push_back(floatProperty("falloff", "Falloff", light->falloff, 0, 1, 0.05f));
            fields.push_back(boolProperty("shadows", "Shadows", light->castsShadows));
            addColor(sections, light->color);
        }
        else if (const auto* effect = std::get_if<scene::Effect>(&node.source))
        {
            section.title = "Effect  /  " + node.name;
            fields.push_back(readOnlyProperty(
                "effect", "Effect", project->catalog->resolve({assets::AssetKind::Particle, effect->id}).displayName));
            fields.push_back(boolProperty("enabled", "Enabled", effect->enabled));
            fields.push_back(floatProperty("intensity", "Intensity", effect->intensityScale, 0, 100, 0.1f));
            fields.push_back(floatProperty("emission", "Brightness", effect->emissionStrength, 0, 100, 0.1f));
        }
        else if (const auto* prefab = std::get_if<scene::PrefabReference>(&node.source))
        {
            section.title = "Linked placement";
            fields.push_back(readOnlyProperty("prefab", "Prefab", prefab->definition->name));
            for (const auto& asset : project->entries)
                if (asset.key() == "prefab:" + prefab->id)
                {
                    fields.push_back(readOnlyProperty("source", "Source", asset.resourcePath));
                    for (const auto& user : asset.users)
                        fields.push_back(readOnlyProperty("uses." + user, "Used by", user));
                }
            const auto action =
                [&](const std::string& id, const std::string& label, ToolCommandType type) -> ToolCommand&
            {
                auto& item        = fields.emplace_back();
                item.kind         = ToolPropertyKind::Action;
                item.id           = id;
                item.displayName  = label;
                item.textValue    = id == "edit" ? "Open" : id == "unique" ? "Copy" : "Unpack";
                item.command.type = type;
                return item.command;
            };
            action("edit", "Edit prefab", ToolCommandType::SelectAsset).value              = "prefab:" + prefab->id;
            action("unique", "Make unique", ToolCommandType::RequestCreate).target.purpose = CreatePurpose::Unique;
            action("unpack", "Expand one level", ToolCommandType::Unpack);
        }
        for (auto i = first; i < sections.size(); ++i)
            for (auto& field : sections[i].properties)
                if (field.kind != ToolPropertyKind::Action)
                    field.command.type = ToolCommandType::EditSource;

        describeTransform(node.local, sections, true);
    }

    void NodeInspector::describeTransform(const TransformComponent&         local,
                                          std::vector<ToolPropertySection>& sections,
                                          bool                              editable)
    {
        constexpr std::array titles{"Position (m)", "Rotation (deg)", "Scale"};
        constexpr std::array axes{"X", "Y", "Z"};
        constexpr std::array steps{0.25f, 15.0f, 0.1f};
        const std::array     vectors{local.position, glm::degrees(local.rotation), local.scale};
        for (std::size_t i = 0; i < vectors.size(); ++i)
        {
            auto& transform       = sections.emplace_back();
            transform.title       = titles[i];
            transform.labelWidth  = 0.16f;
            transform.collapseKey = "local." + std::to_string(i);
            for (std::size_t axis = 0; axis < axes.size(); ++axis)
            {
                auto field = floatProperty(
                    transform.collapseKey + axes[axis], axes[axis], vectors[i][axis], -100000, 100000, steps[i]);
                field.readOnly      = !editable;
                field.command.type  = ToolCommandType::SetLocalTransform;
                field.command.index = i * 3 + axis;
                transform.properties.push_back(std::move(field));
            }
        }
    }

    void NodeInspector::additions(std::vector<gts::ui::UiDropdownOption>& options) const
    {
        options = choices;
        if (options.empty())
            return;
        options.front() = {0, "+ Add object"};
        options.push_back({static_cast<uint32_t>(options.size()), "Group"});
        options.push_back({static_cast<uint32_t>(options.size()), "Terrain"});
        for (const auto label : {"Water / Water Surface", "Water / Watercourse", "Water / Waterfall"})
            options.push_back({static_cast<uint32_t>(options.size()), label});
        for (uint32_t i = 0; i < project->entries.size(); ++i)
        {
            const auto& asset = project->entries[i];
            if (asset.valid && !asset.texture && !asset.surface && asset.error.empty())
                options.push_back({static_cast<uint32_t>(choices.size() + 5 + i),
                                   (asset.prefab ? "Prefab / " : "Model / ") + asset.displayName});
        }
    }

    scene::Node NodeInspector::createAttachment(std::size_t option) const
    {
        scene::Node attachment;
        if (option >= choices.size() + 5)
        {
            const auto& asset = project->entries.at(option - choices.size() - 5);
            attachment.name   = asset.displayName;
            if (asset.prefab)
                attachment.source = scene::PrefabReference{asset.prefab->id, asset.prefab};
            else
            {
                attachment.source.emplace<scene::Visual>().modelId = asset.manifest.id;
                attachment.local.scale                             = asset.manifest.scale;
            }
        }
        else if (option == choices.size())
            attachment.name = "Group";
        else if (option == choices.size() + 1)
        {
            attachment.name = "Terrain";
            attachment.source.emplace<scene::Terrain>();
        }
        else if (option >= choices.size() + 2)
        {
            auto& water = attachment.source.emplace<scene::Water>();
            for (const auto& [key, location] : project->catalog->entries())
                if (key.kind == assets::AssetKind::Texture && location.textureRole == "normal")
                {
                    water.appearance.textureId = key.id;
                    break;
                }
            if (water.appearance.textureId.empty())
                throw std::invalid_argument("Import a normal texture for water first");
            if (option == choices.size() + 2)
            {
                attachment.name = "Water Surface";
                std::get<scene::PaintedWater>(water.shape).fill();
            }
            else if (option == choices.size() + 3)
            {
                attachment.name = "Watercourse";
                water.shape.emplace<scene::Watercourse>();
                water.appearance.shading.flowVelocity = {0, .18f};
            }
            else
            {
                attachment.name = "Waterfall";
                water.shape.emplace<scene::Waterfall>();
                water.appearance.tint    = {.043f, .41f, .49f, .54f};
                water.appearance.shading = {.flowVelocity = {0, 1.17f},
                                            .displacement = .103f,
                                            .turbulence   = .92f,
                                            .deepColor    = {.012f, .19f, .29f},
                                            .absorption   = .07f,
                                            .refraction   = .032f,
                                            .foam         = .49f};
            }
        }
        else if (option == PointLightOption)
        {
            attachment.name   = "Point Light";
            attachment.source = PointLightComponent{};
        }
        else
        {
            if (option < 3 || option - 3 >= project->effects.size())
                throw std::runtime_error("Select an available particle effect");
            const auto& path  = project->effects[option - 3];
            attachment.name   = project->catalog->resolve({assets::AssetKind::Particle, path}).displayName;
            attachment.source = scene::Effect{path};
        }
        return attachment;
    }

    void NodeInspector::editSource(scene::NodeSource& source, const ToolCommand& command) const
    {
        if (auto* water = std::get_if<scene::Water>(&source))
        {
            waterEditor.edit(*water, *project->catalog, command);
            return;
        }
        if (auto* terrain = std::get_if<scene::Terrain>(&source))
        {
            if (command.value == "width")
                terrain->size.x = command.floatValue;
            else if (command.value == "depth")
                terrain->size.y = command.floatValue;
            else if (command.value.starts_with("color") && command.index < 3)
                terrain->tint[command.index] = command.floatValue;
            else if (command.value == "cellsX")
                terrain->resample({command.uintValue, terrain->cells.y});
            else if (command.value == "cellsZ")
                terrain->resample({terrain->cells.x, command.uintValue});
            else
                throw std::runtime_error("Unknown terrain property");
            return;
        }
        if (auto* visual = std::get_if<scene::Visual>(&source))
        {
            if (command.value == "manifest")
            {
                const auto& path = project->entries.at(command.uintValue).manifest.id;
                if (visual->modelId != path)
                {
                    visual->modelId = path;
                    visual->appearance.clear();
                }
            }
            else if (command.value == "appearance")
            {
                const auto& choices  = project->entries;
                const auto  selected = std::ranges::find(choices,
                                                         visual->modelId,
                                                         [](const auto& entry)
                                                         {
                                                            return entry.manifest.id;
                                                         });
                if (selected == choices.end() || !selected->valid)
                    throw std::runtime_error("Select an available visual");
                const auto& variants = selected->manifest.appearances.variants;
                visual->appearance   = command.uintValue ? variants.at(command.uintValue - 1).name : "";
            }
            else if (command.value == "unlit")
                visual->unlit = command.boolValue;
            else if (command.value.starts_with("color") && command.index < 3)
                visual->tint[command.index] = command.floatValue;
            else
                throw std::runtime_error("Unknown visual property");
            return;
        }
        if (auto* light = std::get_if<PointLightComponent>(&source))
        {
            if (command.value == "enabled")
                light->enabled = command.boolValue;
            else if (command.value == "range")
                light->range = command.floatValue;
            else if (command.value == "intensity")
                light->intensity = command.floatValue;
            else if (command.value == "falloff")
                light->falloff = command.floatValue;
            else if (command.value == "shadows")
                light->castsShadows = command.boolValue;
            else if (command.value.starts_with("color") && command.index < 3)
                light->color[command.index] = command.floatValue;
            else
                throw std::runtime_error("Unknown light property");
            return;
        }

        if (!std::holds_alternative<scene::Effect>(source))
            throw std::runtime_error("This node has no editable source properties");
        auto& effect = std::get<scene::Effect>(source);
        if (command.value == "enabled")
            effect.enabled = command.boolValue;
        else if (command.value == "intensity")
            effect.intensityScale = command.floatValue;
        else if (command.value == "emission")
            effect.emissionStrength = command.floatValue;
        else
            throw std::runtime_error("Unknown effect property");
    }
} // namespace gts::tools
