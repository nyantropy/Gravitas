#include "EngineToolShellSystem.h"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <array>
#include <filesystem>
#include <string_view>
#include <string>
#include <utility>
#include "AssetBrowserSession.h"
#include "AssetPreviewWorld.h"
#include "AppearanceInspector.h"
#include "ParticleEditorSession.h"
#include "ParticleEffectAsset.h"
#include "ParticleModuleAuthoring.h"
#include "ParticleTypes.h"
#include "ToolPropertyTypes.h"
#include "ToolStringUtils.h"

namespace gts::tools
{
    void EngineToolShellSystem::fillPropertySections(ToolShellView& view) const
    {
        if (activeWorkspace == ToolWorkspace::Assets && !view.editingEffect)
        {
            const AssetDocument* asset = assetSession.selected();
            if (!asset)
                return;

            if (!asset->users.empty())
            {
                ToolPropertySection users;
                users.title       = "Used by (authored)";
                users.collapseKey = "asset.users";
                for (const auto& reference : asset->users)
                {
                    const auto split = reference.find(" / ");
                    const auto file  = std::filesystem::path(reference.substr(0, split)).stem().string();
                    users.properties.push_back(
                        readOnlyProperty("user." + std::to_string(users.properties.size()),
                                         file,
                                         split == std::string::npos ? "" : reference.substr(split + 3)));
                }
                view.propertySections.push_back(std::move(users));
            }
            if (asset->texture)
            {
                const auto& current = asset->currentTexture();
                auto&       section = view.propertySections.emplace_back();
                section.title       = "Texture import";
                section.properties.push_back(readOnlyProperty("image.file", "File", asset->resourcePath));
                auto& role         = section.properties.emplace_back();
                role.id            = "role";
                role.displayName   = "Usage";
                role.kind          = ToolPropertyKind::Enum;
                role.enabled       = asset->users.empty();
                role.command.type  = ToolCommandType::EditTexture;
                role.command.value = role.id;
                for (uint32_t i = 0; i < assets::textureRoles.size(); ++i)
                {
                    if (current.role == assets::textureRoles[i])
                        role.uintValue = i;
                    role.enumValues.push_back({i, assets::textureRoles[i]});
                }
                auto& mipmaps         = section.properties.emplace_back();
                mipmaps.id            = "mipmaps";
                mipmaps.displayName   = "Mipmaps";
                mipmaps.kind          = ToolPropertyKind::Enum;
                mipmaps.enumValues    = {{0, "Off"}, {1, "On"}};
                mipmaps.uintValue     = current.mipmaps;
                mipmaps.command.type  = ToolCommandType::EditTexture;
                mipmaps.command.value = mipmaps.id;

                if (asset->editable)
                {
                    auto& replace                  = section.properties.emplace_back();
                    replace.id                     = "texture.reimport";
                    replace.displayName            = "Image source";
                    replace.kind                   = ToolPropertyKind::Action;
                    replace.textValue              = "Replace";
                    replace.command.type           = ToolCommandType::RequestCreate;
                    replace.command.target.purpose = CreatePurpose::Reimport;
                    replace.enabled                = !asset->dirty() && !asset->sourceMissing;
                }
                return;
            }
            if (asset->surface)
            {
                const auto& value = asset->currentSurface();
                auto&       main  = view.propertySections.emplace_back();
                main.title        = "Material";
                main.collapseKey  = "material";
                main.labelWidth   = .37f;

                ToolPropertyDescriptor selector;
                selector.id           = "surface.shape";
                selector.displayName  = "Preview on";
                selector.kind         = ToolPropertyKind::Enum;
                selector.uintValue    = asset->previewShape;
                selector.command.type = ToolCommandType::PreviewSurface;
                selector.enumValues   = {{0, "Sphere"}, {1, "Plane"}, {2, "Cube"}};
                for (auto& id : asset->previewModels)
                    selector.enumValues.push_back(
                        {static_cast<uint32_t>(selector.enumValues.size()), asset->catalog->model(id).displayName});
                main.properties.push_back(std::move(selector));
                auto& shader        = main.properties.emplace_back();
                shader.id           = "shader";
                shader.displayName  = "Shader";
                shader.command.type = ToolCommandType::EditSurface;
                shader.kind         = ToolPropertyKind::Enum;
                shader.enumValues   = {{0, "Lit"}, {1, "Unlit"}};
                shader.uintValue    = value.unlit;
                shader.tooltip      = "Unlit resets lighting and toon controls. Undo restores them.";
                for (const auto& t : assets::surfaceTextures)
                {
                    if (value.unlit && t.value != &assets::MaterialResource::baseTexture)
                        continue;
                    auto& map        = main.properties.emplace_back();
                    map.id           = t.key;
                    map.displayName  = t.label;
                    map.command.type = ToolCommandType::EditSurface;
                    map.kind         = ToolPropertyKind::Enum;
                    map.tooltip      = std::string("Import a ") + t.role + " image into Project";
                    for (auto& path : asset->textures.at(t.key))
                    {
                        const auto index = static_cast<uint32_t>(map.enumValues.size());
                        if (!path.empty())
                            map.textureChoices.emplace("texture:" + path, index);
                        if (path == value.*t.value)
                            map.uintValue = index;
                        map.enumValues.push_back(
                            {index,
                             path.empty() ? "None"
                                          : asset->catalog->resolve({assets::AssetKind::Texture, path}).displayName});
                    }
                }
                const auto color = [&](const char* key, const char* label, glm::vec3 rgb)
                {
                    auto& section       = view.propertySections.emplace_back();
                    section.title       = label;
                    section.collapseKey = key;
                    section.labelWidth  = .25f;
                    for (size_t i = 0; i < 3; i++)
                    {
                        auto row          = colorProperty(key + std::to_string(i), i, rgb[i]);
                        row.command.type  = ToolCommandType::EditSurface;
                        row.command.value = key;
                        row.command.index = i;
                        row.showSlider    = true;
                        section.properties.push_back(std::move(row));
                    }
                };
                color("baseColor", "Base color", value.baseColor);
                if (!value.unlit)
                {
                    auto& light       = view.propertySections.emplace_back();
                    light.title       = "Lighting";
                    light.collapseKey = "surface.lighting";
                    for (auto& p : assets::surfaceParameters)
                    {
                        if (p.toon && value.ramp.empty())
                            continue;
                        auto row         = floatProperty(p.key, p.label, value.*p.value, p.minimum, p.maximum, .01f);
                        row.command.type = ToolCommandType::EditSurface;
                        row.showSlider   = p.maximum <= 1;
                        light.properties.push_back(std::move(row));
                    }
                    color("emission", "Emission", value.emission);
                    if (!value.ramp.empty())
                        color("rimColor", "Rim light", value.rimColor);
                }
                return;
            }
            constexpr float assetLabelWidth = 0.21f;
            const auto      playback        = previewCoordinator.assetPlayback(asset);
            if (!playback.clips.empty())
            {
                ToolPropertySection animation;
                animation.title       = "Animation";
                animation.collapseKey = "asset.animation";
                animation.labelWidth  = assetLabelWidth;

                ToolPropertyDescriptor selector;
                selector.id            = "asset.clip";
                selector.displayName   = "Clip";
                selector.kind          = ToolPropertyKind::Enum;
                selector.uintValue     = playback.selected;
                selector.command.type  = ToolCommandType::SelectAssetClip;
                selector.command.index = playback.selected;
                for (const auto& clip : playback.clips)
                    selector.enumValues.push_back({clip.id, clip.name});
                animation.properties.push_back(std::move(selector));

                ToolPropertyDescriptor timeline;
                timeline.id          = "asset.time." + std::to_string(playback.selected);
                timeline.displayName = "Time";
                timeline.kind        = ToolPropertyKind::Timeline;
                timeline.floatValue  = static_cast<float>(playback.timeSeconds);
                timeline.maxFloat    = playback.durationSeconds;
                timeline.floatStep   = 0.01f;
                timeline.enabled     = playback.durationSeconds > 0;
                if (playback.playing)
                    timeline.playback = playback.reverse ? TimelinePlayback::Reverse : TimelinePlayback::Forward;
                timeline.command.type  = ToolCommandType::SeekAssetPreview;
                timeline.command.index = playback.selected;
                animation.properties.push_back(std::move(timeline));
                view.propertySections.push_back(std::move(animation));
            }

            if (!asset->manifest.cloth.empty())
            {
                ToolPropertySection cloth;
                cloth.title       = "Cloth";
                cloth.collapseKey = "asset.cloth";
                cloth.labelWidth  = assetLabelWidth;

                const auto clothCommand = [&](ToolCommandType type)
                {
                    ToolCommand command(type);
                    command.value = asset->manifestPath;
                    command.index = playback.clothSelection;
                    return command;
                };

                ToolPropertyDescriptor selector;
                selector.id          = "asset.cloth.mesh";
                selector.displayName = "Mesh";
                selector.kind        = ToolPropertyKind::Enum;
                selector.uintValue   = playback.clothSelection;
                selector.command     = clothCommand(ToolCommandType::ShowAssetCloth);
                selector.enumValues.push_back({0, "Off"});
                for (const auto& binding : asset->manifest.cloth)
                    selector.enumValues.push_back(
                        {static_cast<uint32_t>(selector.enumValues.size()), binding.simulationNode});
                cloth.properties.push_back(std::move(selector));

                if (playback.clothSelection)
                {
                    ToolPropertyDescriptor mode;
                    mode.id          = "asset.cloth.view";
                    mode.displayName = "View";
                    mode.kind        = ToolPropertyKind::Enum;
                    mode.uintValue   = static_cast<uint32_t>(playback.clothView);
                    mode.enumValues  = {{static_cast<uint32_t>(ClothView::Isolate), "Isolate"},
                                        {static_cast<uint32_t>(ClothView::Overlay), "Overlay"},
                                        {static_cast<uint32_t>(ClothView::Garment), "Garment"}};
                    mode.command     = clothCommand(ToolCommandType::SetAssetClothView);
                    cloth.properties.push_back(std::move(mode));

                    const auto& settings = playback.clothSettings;
                    auto        enabled  = boolProperty("asset.cloth.enabled", "Simulate", settings.enabled);
                    enabled.command      = clothCommand(ToolCommandType::EnableAssetCloth);
                    cloth.properties.push_back(std::move(enabled));
                    if (settings.enabled)
                    {
                        ToolPropertyDescriptor reset;
                        reset.id          = "asset.cloth.reset";
                        reset.displayName = "Pose";
                        reset.kind        = ToolPropertyKind::Action;
                        reset.textValue   = "Reset";
                        reset.command     = clothCommand(ToolCommandType::ResetAssetCloth);
                        cloth.properties.push_back(std::move(reset));
                        for (uint32_t i = 0; i < std::size(ClothParameters); ++i)
                        {
                            const auto& parameter     = ClothParameters[i];
                            auto        control       = floatProperty(std::string("asset.cloth.") + parameter.label,
                                                                      parameter.label,
                                                                      settings.*parameter.member,
                                                                      0,
                                                                      parameter.maximum,
                                                                      parameter.step);
                            control.command           = clothCommand(ToolCommandType::TuneAssetCloth);
                            control.command.uintValue = i;
                            if (parameter.member == &assets::ClothSettings::gravity)
                                control.tooltip = "Gravity in metres per second squared.";
                            else if (parameter.member == &assets::ClothSettings::damping)
                                control.tooltip = "Velocity decay rate per second.";
                            else if (parameter.member == &assets::ClothSettings::thicknessMm)
                                control.tooltip = "Clearance from the body and floor in millimetres.";
                            else if (parameter.member == &assets::ClothSettings::friction)
                                control.tooltip = "Contact friction coefficient. Zero permits free sliding.";
                            else
                                control.tooltip = "Compliance in micrometres per newton. Lower values are stiffer.";
                            cloth.properties.push_back(std::move(control));
                        }
                        cloth.properties.push_back(readOnlyProperty(
                            "asset.cloth.cost", "Solver", toolui::fixed(playback.clothStepMs, 3) + " ms / step"));
                    }
                    else
                    {
                        auto shift =
                            floatProperty("asset.cloth.shift", "Shift X", playback.clothShift, -0.2f, 0.2f, 0.01f);
                        shift.tooltip    = "Preview lateral displacement in metres. Pinned points stay attached.";
                        shift.command    = clothCommand(ToolCommandType::ShiftAssetCloth);
                        shift.showSlider = true;
                        cloth.properties.push_back(std::move(shift));
                    }
                    cloth.properties.push_back(readOnlyProperty("asset.cloth.count",
                                                                "Size",
                                                                std::to_string(playback.particles) + " points, " +
                                                                    std::to_string(playback.triangles) + " triangles"));
                    cloth.properties.push_back(readOnlyProperty("asset.cloth.scale", "Pins", "Blue (0) to red (1)"));
                }
                view.propertySections.push_back(std::move(cloth));
            }

            if (asset->material < playback.parts.size() && playback.styles.size() == playback.parts.size())
                view.propertySections.push_back(describeAppearance(*asset, playback));

            ToolPropertySection manifest;
            manifest.collapseKey = "asset.manifest";
            manifest.labelWidth  = assetLabelWidth;
            manifest.title       = "Manifest";
            manifest.properties.push_back(readOnlyProperty("asset.manifest.path", "Path", asset->resourcePath));
            manifest.properties.push_back(
                readOnlyProperty("asset.manifest.state", "State", asset->valid ? "valid" : "invalid"));
            if (!asset->valid)
            {
                view.propertySections.push_back(std::move(manifest));
                return;
            }

            if (asset->editable)
            {
                auto& reimport                  = manifest.properties.emplace_back();
                reimport.id                     = "asset.reimport";
                reimport.displayName            = "Model source";
                reimport.kind                   = ToolPropertyKind::Action;
                reimport.textValue              = "Replace";
                reimport.command.type           = ToolCommandType::RequestCreate;
                reimport.command.target.purpose = CreatePurpose::Reimport;
                reimport.enabled                = asset->canPlace();
                reimport.tooltip                = "Reimport a self-contained GLB and keep this model ID";
            }
            view.propertySections.push_back(std::move(manifest));
            ToolPropertySection files;
            files.title       = "Files";
            files.collapseKey = "asset.files";
            files.labelWidth  = assetLabelWidth;
            if (!asset->manifest.baseColorTexturePath.empty())
                files.properties.push_back(
                    readOnlyProperty("asset.texture", "Texture", asset->manifest.baseColorTexturePath));
            files.properties.push_back(readOnlyProperty("asset.source", "Source", asset->manifest.sourceModelPath));
            view.propertySections.push_back(std::move(files));

            ToolPropertySection render;
            render.title       = "Render";
            render.collapseKey = "asset.render";
            render.labelWidth  = assetLabelWidth;
            render.properties.push_back(readOnlyProperty(
                "asset.material_mode", "Material", assetMaterialModeSummary(asset->manifest.materialMode)));
            render.properties.push_back(readOnlyProperty("asset.scale", "Scale", vec3Text(asset->manifest.scale)));
            render.properties.push_back(readOnlyProperty("asset.bounds", "Bounds", boundsText(asset->manifest.bounds)));
            render.properties.push_back(
                readOnlyProperty("asset.base", "Base", asset->manifest.baseAtGround ? "grounded" : "authored"));
            render.properties.push_back(readOnlyProperty("asset.preview.camera",
                                                         "Camera",
                                                         asset->manifest.preview.cameraDistance > 0.0f
                                                             ? toolui::fixed(asset->manifest.preview.cameraDistance, 2)
                                                             : "auto"));
            view.propertySections.push_back(std::move(render));
            return;
        }

        const ParticleEffectEmitter* emitter = particleSession.selectedEmitter();
        if (emitter == nullptr)
            return;

        ToolPropertySection emitterSection;
        emitterSection.collapseKey = "particle.emitter";
        emitterSection.title       = "Emitter   /   " + (emitter->name.empty() ? emitter->stableId : emitter->name);
        const auto& program        = emitter->compiledProgram;
        const auto& descriptor     = program.runtimeDescriptor;
        emitterSection.properties.push_back(
            boolProperty(PropertyEmitterEnabled, "Emitter enabled", descriptor.enabled));
        const auto* spawnDefinition = gts::particles::findParticleModuleDefinition("spawn.basic");
        const auto* limit           = gts::particles::findParameterDefinition(spawnDefinition, "maxParticles");
        emitterSection.properties.push_back(uintProperty(PropertyEmitterMaxParticles,
                                                         "Max particles",
                                                         descriptor.maxParticles,
                                                         static_cast<uint32_t>(limit->minValue),
                                                         static_cast<uint32_t>(limit->maxValue),
                                                         16u));
        const auto* emission = gts::particles::findParameterDefinition(spawnDefinition, "emissionRate");
        auto        rate     = floatProperty(PropertyEmitterEmissionRate,
                                             "Emission rate",
                                             descriptor.emissionRate,
                                             emission->minValue,
                                             emission->maxValue,
                                             1.0f);
        rate.showSlider      = true;
        emitterSection.properties.push_back(std::move(rate));
        const auto lifetime =
            std::ranges::find(emitter->modules, "lifetime.basic", &gts::particles::ParticleModuleInstance::typeId);
        if (lifetime != emitter->modules.end())
        {
            const auto* timing      = gts::particles::findParticleModuleDefinition(lifetime->typeId);
            const auto  addLifetime = [&](const char* id, const char* label, const char* key, float value)
            {
                const auto* field      = gts::particles::findParameterDefinition(timing, key);
                const auto [low, high] = ParticleEditorSession::floatParameterBounds(*lifetime, *field);
                emitterSection.properties.push_back(floatProperty(id, label, value, low, high, 0.1f));
            };
            addLifetime(PropertyEmitterLifetimeMin, "Lifetime min", "lifetimeMin", descriptor.lifetimeMin);
            addLifetime(PropertyEmitterLifetimeMax, "Lifetime max", "lifetimeMax", descriptor.lifetimeMax);
        }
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
            moduleSection.title       = "Module";
            if (definition)
                moduleSection.title +=
                    std::string("   /   ") + gts::particles::executionStageLabel(definition->executionStage);

            ToolPropertyDescriptor selector;
            selector.id           = "particle.module.selection";
            selector.displayName  = "Module";
            selector.kind         = ToolPropertyKind::Enum;
            selector.uintValue    = static_cast<uint32_t>(particleSession.selectedModuleIndex());
            selector.command.type = ToolCommandType::SelectModule;
            for (const auto& option : emitter->modules)
            {
                std::string name = option.displayName.empty() ? option.typeId : option.displayName;
                if (!option.enabled)
                    name += " (off)";
                selector.enumValues.push_back({static_cast<uint32_t>(selector.enumValues.size()), std::move(name)});
            }
            moduleSection.properties.push_back(std::move(selector));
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
        parameters.collapseKey = module->typeId;
        const bool color       = module->typeId == "color.basic";
        parameters.title       = color ? "Lifetime and variation" : "Module parameters";
        const bool spawn       = module->typeId == "spawn.basic";
        const bool shapeModule = module->typeId == "shape.basic";
        const auto shape = shapeModule
                               ? static_cast<ParticleEmitterShape>(gts::particles::uintParameter(*module, "shape"))
                               : emitter->compiledProgram.runtimeDescriptor.shape;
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
                static constexpr std::array<std::string_view, 4> channels{
                    "baseTintR", "baseTintG", "baseTintB", "baseTintA"};
                const auto channel = std::ranges::find(channels, parameter.id);
                if (channel != channels.end())
                {
                    auto control = colorProperty(
                        id, channel - channels.begin(), parameter.floatValue, field->minValue, field->maxValue);
                    control.enabled = module->enabled;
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

            if (field && field->assetPicker == gts::particles::ParticleModuleAssetPicker::Texture)
            {
                auto& selector       = parameters.properties.emplace_back();
                selector.id          = std::string(PropertyModuleEnum) + parameter.id;
                selector.displayName = "Texture";
                selector.kind        = ToolPropertyKind::Enum;
                selector.command     = propertyEditCommand(selector.id);
                selector.enabled     = module->enabled;
                selector.enumValues.push_back({0, "None"});
                const auto& entries = assetSession.assets();
                for (uint32_t i = 0; i < entries.size(); ++i)
                    if (const auto& image = entries[i].texture; image && assets::supportsParticleTexture(image->role))
                    {
                        selector.textureChoices.emplace(entries[i].key(), i + 1);
                        selector.enumValues.push_back({i + 1, entries[i].displayName});
                        if (parameter.stringValue == image->id)
                            selector.uintValue = i + 1;
                    }
                continue;
            }
            if (field && field->assetPicker == gts::particles::ParticleModuleAssetPicker::Mesh &&
                gts::particles::uintParameter(*module, "primitive") == static_cast<uint32_t>(ParticlePrimitive::Mesh))
            {
                ToolPropertyDescriptor selector;
                selector.id          = std::string(PropertyModuleEnum) + parameter.id;
                selector.displayName = "Model";
                selector.kind        = ToolPropertyKind::Enum;
                selector.enabled     = module->enabled;
                selector.command     = propertyEditCommand(selector.id);
                const auto& choices  = assetSession.assets();
                for (uint32_t i = 0; i < choices.size(); ++i)
                {
                    const auto& asset = choices[i];
                    if (!asset.valid || asset.manifest.id.empty())
                        continue;
                    selector.enumValues.push_back({i, asset.displayName});
                    if (asset.manifest.id == parameter.stringValue)
                        selector.uintValue = i;
                }
                parameters.properties.push_back(std::move(selector));
                continue;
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
