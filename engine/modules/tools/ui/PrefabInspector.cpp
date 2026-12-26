#include "PrefabInspector.h"

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <variant>

namespace gts::tools
{
    namespace
    {
        void addColor(std::vector<ToolPropertySection>& sections, const glm::vec3& color)
        {
            auto& group       = sections.emplace_back();
            group.title       = "Color";
            group.collapseKey = "prefab.color";
            for (int i = 0; i < 3; ++i)
            {
                auto channel          = colorProperty("color" + std::to_string(i), i, color[i]);
                channel.command.index = i;
                group.properties.push_back(std::move(channel));
            }
        }
    } // namespace

    void PrefabInspector::refreshChoices(const std::filesystem::path& assetsRoot)
    {
        browser.refresh({assetsRoot});
        const auto directory = (assetsRoot / ".." / "particles").lexically_normal();
        if (!particleFiles.refresh({directory}))
            return;
        effects.clear();
        for (const auto& path : particleFiles.files())
            effects.push_back(path.lexically_relative(directory).generic_string());
        std::ranges::sort(effects);
        choices = {{0, "Choose..."}, {1, "Point light"}};
        for (const auto& path : effects)
            choices.push_back({static_cast<uint32_t>(choices.size()),
                               "FX  /  " + std::filesystem::path(path).replace_extension().generic_string()});
    }

    bool PrefabInspector::canAttach(const scene::Node& node)
    {
        return std::holds_alternative<scene::Visual>(node.source) ||
               std::holds_alternative<std::monostate>(node.source);
    }

    std::vector<ToolPropertySection> PrefabInspector::describe(const scene::Node& node) const
    {
        std::vector<ToolPropertySection> sections;
        auto&                            section = sections.emplace_back();
        auto&                            fields  = section.properties;
        section.title                            = node.name;
        if (canAttach(node))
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
            const auto& assets = browser.assets();
            visual.uintValue   = static_cast<uint32_t>(assets.size());
            for (uint32_t i = 0; i < assets.size(); ++i)
            {
                if (!assets[i].valid)
                    continue;
                visual.enumValues.push_back({i, assets[i].displayName});
                if (assets[i].resourcePath == part->manifest)
                    visual.uintValue = i;
            }
            if (visual.uintValue == assets.size())
                visual.enumValues.push_back({visual.uintValue, "Missing visual"});
            fields.push_back(std::move(visual));
            fields.push_back(boolProperty("unlit", "Unlit", part->unlit));
            addColor(sections, part->tint);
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
            fields.push_back(readOnlyProperty("path", "File", effect->path));
            fields.push_back(boolProperty("enabled", "Enabled", effect->enabled));
            fields.push_back(floatProperty("intensity", "Intensity", effect->intensityScale, 0, 100, 0.1f));
            fields.push_back(floatProperty("emission", "Brightness", effect->emissionStrength, 0, 100, 0.1f));
        }

        for (auto& group : sections)
            for (auto& field : group.properties)
                field.command.type = ToolCommandType::EditPrefab;
        return sections;
    }

    scene::Node PrefabInspector::createAttachment(std::size_t option, std::string name, const scene::Node& parent) const
    {
        scene::Node attachment;
        const bool  light = option == 1;
        if (light)
            attachment.source = PointLightComponent{};
        else
        {
            if (option < 2 || option - 2 >= effects.size())
                throw std::runtime_error("Select an available particle effect");
            attachment.source = scene::Effect{effects[option - 2]};
        }
        const auto taken = [&](const std::string& value)
        {
            return std::ranges::find(parent.children, value, &scene::Node::name) != parent.children.end();
        };
        if (name.empty())
        {
            const std::string base = light ? "light" : std::filesystem::path(effects[option - 2]).stem().string();
            name                   = base;
            for (int suffix = 2; taken(name); ++suffix)
                name = base + " " + std::to_string(suffix);
        }
        if (name.find_first_not_of(" \t\r\n") == std::string::npos || taken(name))
            throw std::runtime_error("Choose a unique, nonblank attachment name");
        attachment.name = std::move(name);
        return attachment;
    }

    void PrefabInspector::editSource(scene::NodeSource& source, const ToolCommand& command) const
    {
        if (auto* visual = std::get_if<scene::Visual>(&source))
        {
            if (command.value == "manifest")
                visual->manifest = browser.assets().at(command.uintValue).resourcePath;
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

        if (std::holds_alternative<std::monostate>(source))
            throw std::runtime_error("Groups have no source properties");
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
