#include "EngineToolShellSystem.h"
#include "ParticleEffectRegistry.h"
#include "RenderingControllerContext.h"
#include "UiControllerContext.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "AssetBrowserSession.h"
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "EditorPreviewRenderData.h"
#include "EngineToolInputCaptureSystem.h"
#include "EngineToolPreviewCoordinator.h"
#include "IResourceProvider.h"
#include "EngineToolShellComposition.h"
#include "EngineToolStateComponent.h"
#include "EngineToolWorkspaceComponent.h"
#include "GraphicsConstants.h"
#include "GtsPaths.h"
#include "InputBindingRegistry.h"
#include "ParticleEditorSession.h"
#include "ParticleEffectAsset.h"
#include "ParticleEmitterComponent.h"
#include "ParticleModuleAuthoring.h"
#include "RegisteredSceneInfo.h"
#include "TimeContext.h"
#include "ToolLaunchPreset.h"
#include "ToolStringUtils.h"
#include "UiSystem.h"

namespace gts::tools
{
    void EngineToolShellSystem::fillPropertySections(ToolShellView& view) const
    {
        if (activeWorkspace == ToolWorkspace::World)
        {
            ToolPropertySection scene;
            scene.title = "Scene Inspector";
            scene.properties.push_back(readOnlyProperty(
                "world.scene.active", "Active scene", view.activeSceneName.empty() ? "none" : view.activeSceneName));
            scene.properties.push_back(
                readOnlyProperty("world.scene.count", "Registered scenes", std::to_string(view.sceneTotal)));
            scene.properties.push_back(readOnlyProperty("world.scene.commands", "Scene changes", "engine commands"));
            scene.properties.push_back(readOnlyProperty("world.viewport", "Viewport", "runtime scene"));
            view.propertySections.push_back(std::move(scene));
            return;
        }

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

        if (!particleSession.hasAsset())
        {
            ToolPropertySection empty;
            empty.title = "Particle Inspector";
            empty.properties.push_back(readOnlyProperty("particle.empty.asset", "Asset", "Select a particle asset"));
            empty.properties.push_back(readOnlyProperty("particle.empty.preview", "Preview", "separate viewport"));
            view.propertySections.push_back(std::move(empty));
            return;
        }

        const ParticleEffectAsset& asset = particleSession.asset();
        ToolPropertySection        effect;
        effect.title = "Effect";
        effect.properties.push_back(readOnlyProperty("particle.effect.name", "Name", particleSession.title()));
        effect.properties.push_back(
            readOnlyProperty("particle.effect.emitters", "Emitters", std::to_string(asset.emitters.size())));
        view.propertySections.push_back(std::move(effect));

        const ParticleEffectEmitter* emitter = particleSession.selectedEmitter();
        if (emitter == nullptr)
            return;

        ToolPropertySection emitterSection;
        emitterSection.title = "Emitter";
        emitterSection.properties.push_back(readOnlyProperty(
            "particle.emitter.name", "Name", emitter->name.empty() ? emitter->stableId : emitter->name));
        emitterSection.properties.push_back(
            boolProperty(PropertyEmitterEnabled, "Enabled", emitter->descriptor.enabled));
        emitterSection.properties.push_back(uintProperty(
            PropertyEmitterMaxParticles, "Max particles", emitter->descriptor.maxParticles, 1u, 4096u, 16u));
        emitterSection.properties.push_back(floatProperty(
            PropertyEmitterEmissionRate, "Emission rate", emitter->descriptor.emissionRate, 0.0f, 512.0f, 1.0f));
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
        view.propertySections.push_back(std::move(emitterSection));

        if (const gts::particles::ParticleModuleInstance* module = particleSession.selectedModule())
        {
            ToolPropertySection moduleSection;
            moduleSection.title = "Module";
            moduleSection.properties.push_back(readOnlyProperty(
                "particle.module.name", "Name", module->displayName.empty() ? module->typeId : module->displayName));
            moduleSection.properties.push_back(boolProperty(PropertyModuleEnabled, "Enabled", module->enabled));
            view.propertySections.push_back(std::move(moduleSection));

            ToolPropertySection parameters;
            parameters.title                                 = "Module Parameters";
            constexpr size_t MaxDisplayedModuleParameterRows = 18;
            const bool       hasHiddenParameters = module->parameters.size() > MaxDisplayedModuleParameterRows;
            const size_t     parameterCount =
                hasHiddenParameters ? MaxDisplayedModuleParameterRows - 1 : module->parameters.size();
            for (size_t i = 0; i < parameterCount; ++i)
            {
                const gts::particles::ParticleModuleParameter& parameter = module->parameters[i];
                parameters.properties.push_back(readOnlyProperty("particle.module.parameter." + parameter.id,
                                                                 parameterLabel(*module, parameter),
                                                                 parameterValueText(*module, parameter)));
            }
            if (hasHiddenParameters)
            {
                parameters.properties.push_back(
                    readOnlyProperty("particle.module.parameter.more",
                                     "More",
                                     std::to_string(module->parameters.size() - parameterCount) + " hidden"));
            }
            if (!parameters.properties.empty())
                view.propertySections.push_back(std::move(parameters));
        }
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

    std::string EngineToolShellSystem::parameterLabel(const gts::particles::ParticleModuleInstance&  module,
                                                      const gts::particles::ParticleModuleParameter& parameter)
    {
        const auto* definition = findParameterDefinition(module, parameter);
        return definition && !definition->label.empty() ? definition->label : parameter.id;
    }

    std::string EngineToolShellSystem::parameterValueText(const gts::particles::ParticleModuleInstance&  module,
                                                          const gts::particles::ParticleModuleParameter& parameter)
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
            if (const auto* definition = findParameterDefinition(module, parameter))
            {
                const auto option = std::find_if(definition->enumOptions.begin(),
                                                 definition->enumOptions.end(),
                                                 [&](const auto& candidate)
                                                 {
                                                     return candidate.value == parameter.uintValue;
                                                 });
                if (option != definition->enumOptions.end())
                    return option->label;
            }
            return std::to_string(parameter.uintValue);
        }
        case Type::String:
            return parameter.stringValue.empty() ? "<empty>" : toolui::compact(parameter.stringValue, 26);
        case Type::FloatCurve:
            return std::to_string(parameter.floatCurveValue.size()) + " keys";
        case Type::ColorGradient:
            return std::to_string(parameter.colorGradientValue.size()) + " colors";
        case Type::BurstTimeline:
            return std::to_string(parameter.burstTimelineValue.size()) + " bursts";
        }
        return {};
    }

    const gts::particles::ParticleModuleParameterDefinition*
    EngineToolShellSystem::findParameterDefinition(const gts::particles::ParticleModuleInstance&  module,
                                                   const gts::particles::ParticleModuleParameter& parameter)
    {
        const auto* definition = gts::particles::findParticleModuleDefinition(module.typeId);
        if (!definition)
            return nullptr;
        const auto found = std::find_if(definition->parameters.begin(),
                                        definition->parameters.end(),
                                        [&](const auto& candidate)
                                        {
                                            return candidate.id == parameter.id;
                                        });
        return found == definition->parameters.end() ? nullptr : &*found;
    }
} // namespace gts::tools
