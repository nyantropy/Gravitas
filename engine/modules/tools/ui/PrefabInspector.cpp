#include "PrefabInspector.h"

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <variant>

#include "ParticleEditorSession.h"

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
        effects.clear();
        ParticleEditorSession::collectFiles(directory, effects);
        for (auto& path : effects)
            path = std::filesystem::path(path).lexically_relative(directory).generic_string();
        std::ranges::sort(effects);
        choices = {{0, "Choose..."}, {1, "Point light"}};
        for (const auto& path : effects)
            choices.push_back({static_cast<uint32_t>(choices.size()),
                               "FX  /  " + std::filesystem::path(path).replace_extension().generic_string()});
    }

    std::vector<ToolPropertySection>
    PrefabInspector::describe(const rendering::VisualPrefabPart&       part,
                              const rendering::VisualPrefabAttachment* attachment) const
    {
        std::vector<ToolPropertySection> sections;
        auto&                            section = sections.emplace_back();
        auto&                            fields  = section.properties;
        if (!attachment)
        {
            section.title      = part.name;
            section.labelWidth = 0.35f;
            ToolPropertyDescriptor selector;
            selector.id          = "attach";
            selector.displayName = "Attach";
            selector.kind        = ToolPropertyKind::Enum;
            selector.enumValues  = choices;
            fields.push_back(std::move(selector));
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
                if (assets[i].resourcePath == part.manifest)
                    visual.uintValue = i;
            }
            if (visual.uintValue == assets.size())
                visual.enumValues.push_back({visual.uintValue, "Missing visual"});
            fields.push_back(std::move(visual));
            fields.push_back(boolProperty("unlit", "Unlit tint", part.unlitTint.has_value()));
            if (part.unlitTint)
                addColor(sections, *part.unlitTint);
        }
        else if (const auto* light = std::get_if<PointLightComponent>(&attachment->source))
        {
            section.title = "Point light  /  " + attachment->name;
            fields.push_back(boolProperty("enabled", "Enabled", light->enabled));
            fields.push_back(floatProperty("range", "Range", light->range, 0, 1000, 0.25f));
            fields.push_back(floatProperty("intensity", "Intensity", light->intensity, 0, 10000, 0.25f));
            fields.push_back(floatProperty("falloff", "Falloff", light->falloff, 0, 1, 0.05f));
            fields.push_back(boolProperty("shadows", "Shadows", light->castsShadows));
            addColor(sections, light->color);
        }
        else
        {
            const auto& effect = std::get<rendering::VisualPrefabEffect>(attachment->source);
            section.title      = "Effect  /  " + attachment->name;
            fields.push_back(readOnlyProperty("path", "File", effect.path));
            fields.push_back(boolProperty("enabled", "Enabled", effect.enabled));
            fields.push_back(floatProperty("intensity", "Intensity", effect.intensityScale, 0, 100, 0.1f));
            fields.push_back(floatProperty("emission", "Brightness", effect.emissionStrength, 0, 100, 0.1f));
        }

        for (auto& group : sections)
            for (auto& field : group.properties)
                field.command.type = ToolCommandType::EditPrefab;
        return sections;
    }

    rendering::VisualPrefabAttachment PrefabInspector::createAttachment(std::size_t                        option,
                                                                        std::string                        name,
                                                                        const rendering::VisualPrefabPart& part) const
    {
        rendering::VisualPrefabAttachment attachment;
        const bool                        light = option == 1;
        if (!light)
        {
            if (option < 2 || option - 2 >= effects.size())
                throw std::runtime_error("Select an available particle effect");
            attachment.source = rendering::VisualPrefabEffect{effects[option - 2]};
        }
        const auto taken = [&](const std::string& value)
        {
            return std::ranges::find(part.attachments, value, &rendering::VisualPrefabAttachment::name) !=
                   part.attachments.end();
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

    void PrefabInspector::editAttachment(rendering::VisualPrefabAttachment& attachment, const ToolCommand& command)
    {
        if (auto* light = std::get_if<PointLightComponent>(&attachment.source))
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

        auto& effect = std::get<rendering::VisualPrefabEffect>(attachment.source);
        if (command.value == "enabled")
            effect.enabled = command.boolValue;
        else if (command.value == "intensity")
            effect.intensityScale = command.floatValue;
        else if (command.value == "emission")
            effect.emissionStrength = command.floatValue;
        else
            throw std::runtime_error("Unknown effect property");
    }

    void PrefabInspector::editPart(rendering::VisualPrefabPart& part, const ToolCommand& command) const
    {
        if (command.value == "manifest")
            part.manifest = browser.assets().at(command.uintValue).resourcePath;
        else if (command.value == "unlit")
        {
            if (command.boolValue)
                part.unlitTint = glm::vec3(1);
            else
                part.unlitTint.reset();
        }
        else if (command.value.starts_with("color") && command.index < 3 && part.unlitTint)
            (*part.unlitTint)[command.index] = command.floatValue;
        else
            throw std::runtime_error("Unknown part property");
    }
} // namespace gts::tools
