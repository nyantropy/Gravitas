#include "EngineToolShellSystem.h"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <iterator>
#include <string>
#include <utility>
#include "AssetBrowserSession.h"
#include "ParticleEditorSession.h"
#include "ParticleEffectAsset.h"
#include "ParticleModuleAuthoring.h"
#include "ParticleTypes.h"
#include "ToolPropertyTypes.h"
#include "ToolStringUtils.h"
#include "ToolTheme.h"

namespace gts::tools
{
    void EngineToolShellSystem::fillPropertySections(ToolShellView& view) const
    {
        if (activeWorkspace == ToolWorkspace::Assets)
        {
            const AssetBrowserEntry* asset = assetSession.selected();
            if (asset == nullptr)
            {
                ToolPropertySection empty;
                empty.title = "Asset Inspector";
                empty.properties.push_back(
                    readOnlyProperty("asset.browser.count", "Assets", std::to_string(view.assetTotal)));
                empty.properties.push_back(readOnlyProperty("asset.browser.selection", "Selection", "none"));
                view.propertySections.push_back(std::move(empty));
                return;
            }

            ToolPropertySection manifest;
            manifest.title = "Manifest";
            manifest.properties.push_back(
                readOnlyProperty("asset.manifest.path", "Path", toolui::compact(asset->manifestPath, 38)));
            manifest.properties.push_back(
                readOnlyProperty("asset.manifest.state", "State", asset->valid ? "valid" : "invalid"));
            if (!asset->valid)
            {
                manifest.properties.push_back(
                    readOnlyProperty("asset.manifest.error", "Error", toolui::compact(asset->error, 40)));
                view.propertySections.push_back(std::move(manifest));
                return;
            }

            manifest.properties.push_back(readOnlyProperty("asset.id", "Id", asset->manifest.id));
            manifest.properties.push_back(readOnlyProperty("asset.display_name", "Name", asset->manifest.displayName));
            view.propertySections.push_back(std::move(manifest));

            ToolPropertySection files;
            files.title = "Files";
            files.properties.push_back(
                readOnlyProperty("asset.model", "Model", toolui::compact(asset->manifest.modelPath, 40)));
            files.properties.push_back(
                readOnlyProperty("asset.texture",
                                 "Texture",
                                 asset->manifest.fallbackTexturePath.empty()
                                     ? "none"
                                     : toolui::compact(asset->manifest.fallbackTexturePath, 40)));
            files.properties.push_back(readOnlyProperty("asset.source",
                                                        "Source",
                                                        asset->manifest.sourceModelPath.empty()
                                                            ? "none"
                                                            : toolui::compact(asset->manifest.sourceModelPath, 40)));
            view.propertySections.push_back(std::move(files));

            ToolPropertySection render;
            render.title = "Render";
            render.properties.push_back(readOnlyProperty(
                "asset.material_mode", "Material", assetMaterialModeSummary(asset->manifest.materialMode)));
            render.properties.push_back(readOnlyProperty("asset.scale", "Scale", vec3Text(asset->manifest.scale)));
            render.properties.push_back(readOnlyProperty("asset.bounds", "Bounds", boundsText(asset->manifest.bounds)));
            render.properties.push_back(
                readOnlyProperty("asset.base", "Base", asset->manifest.baseAtGround ? "grounded" : "authored"));
            render.properties.push_back(readOnlyProperty(
                "asset.preview.camera", "Camera", toolui::fixed(asset->manifest.preview.cameraDistance, 2)));
            view.propertySections.push_back(std::move(render));
            return;
        }

        const ParticleEffectEmitter* emitter = particleSession.selectedEmitter();
        if (emitter == nullptr)
            return;

        ToolPropertySection emitterSection;
        emitterSection.collapseKey = "particle.emitter";
        emitterSection.title       = "Emitter   /   " + (emitter->name.empty() ? emitter->stableId : emitter->name);
        emitterSection.properties.push_back(
            boolProperty(PropertyEmitterEnabled, "Emitter enabled", emitter->descriptor.enabled));
        emitterSection.properties.push_back(uintProperty(
            PropertyEmitterMaxParticles, "Max particles", emitter->descriptor.maxParticles, 1u, 4096u, 16u));
        auto rate = floatProperty(
            PropertyEmitterEmissionRate, "Emission rate", emitter->descriptor.emissionRate, 0.0f, 512.0f, 1.0f);
        rate.showSlider = true;
        emitterSection.properties.push_back(std::move(rate));
        emitterSection.properties.push_back(floatProperty(PropertyEmitterLifetimeMin,
                                                          "Lifetime min",
                                                          emitter->descriptor.lifetimeMin,
                                                          0.01f,
                                                          std::max(0.01f, emitter->descriptor.lifetimeMax),
                                                          0.10f));
        emitterSection.properties.push_back(floatProperty(PropertyEmitterLifetimeMax,
                                                          "Lifetime max",
                                                          emitter->descriptor.lifetimeMax,
                                                          emitter->descriptor.lifetimeMin,
                                                          60.0f,
                                                          0.10f));
        const auto& program = emitter->compiledProgram;
        emitterSection.properties.push_back(
            readOnlyProperty("particle.emitter.program",
                             "Program",
                             program.valid ? std::to_string(program.modules.size()) + " compiled modules" : "Invalid"));
        view.propertySections.push_back(std::move(emitterSection));

        const auto* module     = particleSession.selectedModule();
        const auto* definition = module ? gts::particles::findParticleModuleDefinition(module->typeId) : nullptr;
        if (module)
        {
            ToolPropertySection moduleSection;
            moduleSection.collapseKey = "particle.module";
            moduleSection.title =
                "Module   /   " + (module->displayName.empty() ? module->typeId : module->displayName);
            moduleSection.properties.push_back(readOnlyProperty(
                "particle.module.stage",
                "Stage",
                definition ? gts::particles::executionStageLabel(definition->executionStage) : "Unknown"));
            moduleSection.properties.push_back(boolProperty(PropertyModuleEnabled, "Module enabled", module->enabled));
            view.propertySections.push_back(std::move(moduleSection));
        }

        if (!program.diagnostics.empty())
        {
            ToolPropertySection diagnostics;
            diagnostics.title = "Diagnostics";
            for (size_t i = 0; i < program.diagnostics.size(); ++i)
            {
                const auto& diagnostic = program.diagnostics[i];
                const bool  error = diagnostic.severity == gts::particles::ParticleModuleGraphDiagnosticSeverity::Error;
                std::string label = error ? "Error" : "Warning";
                const auto& source =
                    diagnostic.moduleStableId.empty() ? diagnostic.moduleTypeId : diagnostic.moduleStableId;
                if (!source.empty())
                    label += " / " + source;
                diagnostics.properties.push_back(
                    readOnlyProperty("particle.emitter.diagnostic." + std::to_string(i), label, diagnostic.message));
            }
            view.propertySections.push_back(std::move(diagnostics));
        }

        if (!module || module->parameters.empty())
            return;

        ToolPropertySection tint;
        tint.collapseKey = "particle.tint";
        tint.title       = "Base tint";
        ToolPropertySection parameters;
        parameters.collapseKey    = module->typeId;
        const bool color          = module->typeId == "color.basic";
        parameters.title          = color ? "Lifetime and variation" : "Module parameters";
        const bool spawn = module->typeId == "spawn.basic";
        const bool shapeModule = module->typeId == "shape.basic";
        const auto shape = shapeModule
                               ? static_cast<ParticleEmitterShape>(gts::particles::uintParameter(*module, "shape"))
                               : emitter->descriptor.shape;
        for (const auto& parameter : module->parameters)
        {
            // These values already have controls in the emitter section.
            if (spawn &&
                (parameter.id == "emitterEnabled" || parameter.id == "emissionRate" || parameter.id == "maxParticles"))
                continue;
            if (module->typeId == "lifetime.basic" && (parameter.id == "lifetimeMin" || parameter.id == "lifetimeMax"))
                continue;

            const auto* field = gts::particles::findParameterDefinition(definition, parameter.id);
            if (field && field->applicableShape && *field->applicableShape != shape)
                continue;

            const std::string id = std::string(PropertyModuleParameter) + parameter.id;
            if (color && field)
            {
                struct TintChannel
                {
                    const char*      id;
                    const char*      label;
                    ToolColorChannel channel;
                };
                static constexpr TintChannel channels[] = {{"baseTintR", "Red", {&UiColor::r, ToolTheme::curveRed}},
                                                           {"baseTintG", "Green", {&UiColor::g, ToolTheme::curveGreen}},
                                                           {"baseTintB", "Blue", {&UiColor::b, ToolTheme::curveBlue}},
                                                           {"baseTintA", "Alpha", {&UiColor::a, ToolTheme::alpha}}};
                const auto                   channel    = std::ranges::find(channels, parameter.id, &TintChannel::id);
                if (channel != std::end(channels))
                {
                    auto control = floatProperty(
                        id, channel->label, parameter.floatValue, field->minValue, field->maxValue, 0.01f);
                    control.colorChannel = channel->channel;
                    control.enabled      = module->enabled;
                    tint.properties.push_back(std::move(control));
                    continue;
                }
            }

            std::string label = field && !field->label.empty() ? field->label : parameter.id;
            if (!label.empty() && std::ranges::none_of(label,
                                                       [](unsigned char ch)
                                                       {
                                                           return std::islower(ch);
                                                       }))
            {
                std::replace(label.begin(), label.end(), '_', ' ');
                for (size_t i = 1; i < label.size(); ++i)
                    label[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(label[i])));
            }

            if (shapeModule && field && parameter.id == "shape")
            {
                ToolPropertyDescriptor selector;
                selector.id          = std::string(PropertyModuleEnum) + parameter.id;
                selector.displayName = label;
                selector.kind        = ToolPropertyKind::Enum;
                selector.enabled     = module->enabled;
                selector.uintValue   = parameter.uintValue;
                selector.command     = propertyEditCommand(selector.id);
                for (const auto& option : field->enumOptions)
                    selector.enumValues.push_back({option.value, option.label});
                parameters.properties.push_back(std::move(selector));
                continue;
            }

            if (field &&
                (field->applicableShape || (spawn && (parameter.id == "intensity" || parameter.id == "effectScale"))))
            {
                const auto [minimum, maximum] = ParticleEditorSession::floatParameterBounds(*module, *field);
                auto control = floatProperty(id, label, parameter.floatValue, minimum, maximum, spawn ? 0.05f : 0.01f);
                control.showSlider = spawn;
                control.enabled    = module->enabled;
                parameters.properties.push_back(std::move(control));
            }
            else
                parameters.properties.push_back(readOnlyProperty(id, label, parameterValueText(parameter, field)));
        }
        if (!tint.properties.empty())
            view.propertySections.push_back(std::move(tint));
        if (!parameters.properties.empty())
            view.propertySections.push_back(std::move(parameters));
    }

    ToolCommand EngineToolShellSystem::propertyEditCommand(const std::string& id)
    {
        ToolCommand command;
        command.type  = ToolCommandType::EditProperty;
        command.value = id;
        return command;
    }

    ToolPropertyDescriptor EngineToolShellSystem::readOnlyProperty(const std::string& id,
                                                                   const std::string& displayName,
                                                                   const std::string& value)
    {
        ToolPropertyDescriptor descriptor;
        descriptor.id          = id;
        descriptor.displayName = displayName;
        descriptor.kind        = ToolPropertyKind::ReadOnlyText;
        descriptor.readOnly    = true;
        descriptor.textValue   = value;
        return descriptor;
    }

    ToolPropertyDescriptor
    EngineToolShellSystem::boolProperty(const std::string& id, const std::string& displayName, bool value)
    {
        ToolPropertyDescriptor descriptor;
        descriptor.id          = id;
        descriptor.displayName = displayName;
        descriptor.kind        = ToolPropertyKind::Bool;
        descriptor.boolValue   = value;
        descriptor.command     = propertyEditCommand(id);
        return descriptor;
    }

    ToolPropertyDescriptor EngineToolShellSystem::floatProperty(
        const std::string& id, const std::string& displayName, float value, float minValue, float maxValue, float step)
    {
        ToolPropertyDescriptor descriptor;
        descriptor.id          = id;
        descriptor.displayName = displayName;
        descriptor.kind        = ToolPropertyKind::Float;
        descriptor.floatValue  = value;
        descriptor.minFloat    = minValue;
        descriptor.maxFloat    = maxValue;
        descriptor.floatStep   = step;
        descriptor.command     = propertyEditCommand(id);
        return descriptor;
    }

    ToolPropertyDescriptor EngineToolShellSystem::uintProperty(const std::string& id,
                                                               const std::string& displayName,
                                                               uint32_t           value,
                                                               uint32_t           minValue,
                                                               uint32_t           maxValue,
                                                               uint32_t           step)
    {
        ToolPropertyDescriptor descriptor;
        descriptor.id          = id;
        descriptor.displayName = displayName;
        descriptor.kind        = ToolPropertyKind::UInt;
        descriptor.uintValue   = value;
        descriptor.minUInt     = minValue;
        descriptor.maxUInt     = maxValue;
        descriptor.uintStep    = step;
        descriptor.command     = propertyEditCommand(id);
        return descriptor;
    }

    std::string
    EngineToolShellSystem::parameterValueText(const gts::particles::ParticleModuleParameter&           parameter,
                                              const gts::particles::ParticleModuleParameterDefinition* definition)
    {
        using Type = gts::particles::ParticleModuleParameterType;
        switch (parameter.type)
        {
        case Type::Float:
            return toolui::fixed(parameter.floatValue);
        case Type::UInt:
            return std::to_string(parameter.uintValue);
        case Type::Bool:
            return parameter.boolValue ? "true" : "false";
        case Type::Enum:
        {
            if (definition)
            {
                const auto option = std::ranges::find(
                    definition->enumOptions, parameter.uintValue, &gts::particles::ParticleModuleEnumOption::value);
                if (option != definition->enumOptions.end())
                    return option->label;
            }
            return std::to_string(parameter.uintValue);
        }
        case Type::String:
            return parameter.stringValue.empty() ? "<empty>" : parameter.stringValue;
        case Type::FloatCurve:
            return std::to_string(parameter.floatCurveValue.size()) + " keys";
        case Type::ColorGradient:
            return std::to_string(parameter.colorGradientValue.size()) + " colors";
        case Type::BurstTimeline:
            return parameter.burstTimelineValue.size() == 1
                       ? "1 burst"
                       : std::to_string(parameter.burstTimelineValue.size()) + " bursts";
        }
        return {};
    }
} // namespace gts::tools
