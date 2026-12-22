#include "ParticleEditorSession.h"
#include "ParticleGraphAuthoring.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <variant>
#include "ParticleEffectAsset.h"
#include "ParticleEffectAssetIO.h"
#include "ParticleModuleAuthoring.h"
#include "ParticleProgramCompiler.h"
#include "ToolStringUtils.h"

namespace gts::tools
{
    bool ParticleEditorSession::hasAsset() const
    {
        return loaded;
    }

    bool ParticleEditorSession::isDirty() const
    {
        return dirty;
    }

    bool ParticleEditorSession::isPlaying() const
    {
        return !playbackPaused;
    }

    bool ParticleEditorSession::isPaused() const
    {
        return playbackPaused;
    }

    float ParticleEditorSession::timeScale() const
    {
        return playbackTimeScale;
    }

    const std::string& ParticleEditorSession::path() const
    {
        return currentPath;
    }

    const ParticleEffectAsset& ParticleEditorSession::asset() const
    {
        return currentAsset;
    }

    size_t ParticleEditorSession::selectedEmitterIndex() const
    {
        return emitterIndex;
    }

    size_t ParticleEditorSession::selectedModuleIndex() const
    {
        return moduleIndex;
    }

    bool ParticleEditorSession::open(const std::string& path, std::string& status, bool protectDirty, bool forceReload)
    {
        if (path.empty())
            return false;

        if (protectDirty && dirty && path != currentPath)
        {
            status = "SAVE OR RELOAD PARTICLE EFFECT FIRST";
            return false;
        }

        if (!forceReload && path == currentPath && loaded)
            return false;

        ParticleEffectAsset loadedAsset;
        if (!gts::particles::loadParticleEffectAsset(path, loadedAsset))
        {
            status = "OPEN PARTICLE EFFECT FAILED";
            return false;
        }

        gts::particles::compileParticleEffectAsset(loadedAsset);
        currentAsset      = std::move(loadedAsset);
        currentPath       = path;
        loaded            = true;
        dirty             = false;
        playbackPaused    = false;
        playbackTimeScale = 1.0f;
        emitterIndex      = 0;
        moduleIndex       = 0;
        status            = "OPENED " + toolui::fileName(path);
        return true;
    }

    bool ParticleEditorSession::save(std::string& status)
    {
        if (!loaded || currentPath.empty())
        {
            status = "NO PARTICLE EFFECT SELECTED";
            return false;
        }

        ParticleEffectAsset saveAsset = currentAsset;
        saveAsset.schemaVersion       = CurrentParticleEffectSchemaVersion;
        if (saveAsset.metadata.name.empty())
            saveAsset.metadata.name = std::filesystem::path(currentPath).stem().string();

        for (ParticleEffectEmitter& emitter : saveAsset.emitters)
        {
            recompileEmitter(emitter);
            emitter.descriptor.effectPath.clear();
            emitter.descriptor.effectEmitterId.clear();
            emitter.descriptor.schemaVersion = CurrentParticleEmitterSchemaVersion;
            emitter.compiledProgram.runtimeDescriptor.effectPath.clear();
            emitter.compiledProgram.runtimeDescriptor.effectEmitterId.clear();
        }

        if (!gts::particles::saveParticleEffectAsset(currentPath, saveAsset))
        {
            status = "SAVE PARTICLE EFFECT FAILED";
            return false;
        }

        currentAsset = std::move(saveAsset);
        dirty        = false;
        status       = "SAVED " + toolui::fileName(currentPath);
        return true;
    }

    bool ParticleEditorSession::reload(std::string& status)
    {
        if (currentPath.empty())
        {
            status = "NO PARTICLE EFFECT SELECTED";
            return false;
        }

        const std::string pathToReload = currentPath;
        const bool        changed      = open(pathToReload, status, false, true);
        if (changed)
            status = "RELOADED " + toolui::fileName(pathToReload);
        return changed;
    }

    void ParticleEditorSession::togglePlayback(std::string& status)
    {
        if (!loaded)
            return;

        playbackPaused = !playbackPaused;
        status         = playbackPaused ? "PARTICLE PREVIEW PAUSED" : "PARTICLE PREVIEW PLAYING";
    }

    void ParticleEditorSession::selectEmitter(size_t index)
    {
        emitterIndex = index;
        moduleIndex  = 0;
        clampSelection();
    }

    void ParticleEditorSession::selectModule(size_t index)
    {
        moduleIndex = index;
        clampSelection();
    }

    bool ParticleEditorSession::setSelectedEmitterEnabled(bool enabled, std::string& status)
    {
        ParticleEffectEmitter* emitter = selectedEmitter();
        if (emitter == nullptr)
        {
            status = "NO EMITTER SELECTED";
            return false;
        }

        if (emitter->descriptor.enabled == enabled)
            return false;

        emitter->descriptor.enabled = enabled;
        syncSelectedEmitterModuleParameters(*emitter);
        recompileEmitter(*emitter);
        dirty  = true;
        status = emitter->descriptor.enabled ? "EMITTER ENABLED" : "EMITTER DISABLED";
        return true;
    }

    bool ParticleEditorSession::setSelectedEmitterMaxParticles(uint32_t maxParticles, std::string& status)
    {
        ParticleEffectEmitter* emitter = selectedEmitter();
        if (emitter == nullptr)
        {
            status = "NO EMITTER SELECTED";
            return false;
        }

        const uint32_t clamped = std::max(1u, maxParticles);
        if (emitter->descriptor.maxParticles == clamped)
            return false;

        emitter->descriptor.maxParticles = clamped;
        syncSelectedEmitterModuleParameters(*emitter);
        recompileEmitter(*emitter);
        dirty  = true;
        status = "MAX PARTICLES UPDATED";
        return true;
    }

    bool ParticleEditorSession::setSelectedEmitterEmissionRate(float emissionRate, std::string& status)
    {
        ParticleEffectEmitter* emitter = selectedEmitter();
        if (emitter == nullptr)
        {
            status = "NO EMITTER SELECTED";
            return false;
        }

        const float clamped = std::max(0.0f, emissionRate);
        if (emitter->descriptor.emissionRate == clamped)
            return false;

        emitter->descriptor.emissionRate = clamped;
        syncSelectedEmitterModuleParameters(*emitter);
        recompileEmitter(*emitter);
        dirty  = true;
        status = "EMISSION RATE UPDATED";
        return true;
    }

    bool ParticleEditorSession::setSelectedEmitterLifetimeMin(float lifetimeMin, std::string& status)
    {
        ParticleEffectEmitter* emitter = selectedEmitter();
        if (emitter == nullptr)
        {
            status = "NO EMITTER SELECTED";
            return false;
        }

        const float clamped = std::clamp(lifetimeMin, 0.01f, std::max(0.01f, emitter->descriptor.lifetimeMax));
        if (emitter->descriptor.lifetimeMin == clamped)
            return false;

        emitter->descriptor.lifetimeMin = clamped;
        syncSelectedEmitterModuleParameters(*emitter);
        recompileEmitter(*emitter);
        dirty  = true;
        status = "LIFETIME MIN UPDATED";
        return true;
    }

    bool ParticleEditorSession::setSelectedEmitterLifetimeMax(float lifetimeMax, std::string& status)
    {
        ParticleEffectEmitter* emitter = selectedEmitter();
        if (emitter == nullptr)
        {
            status = "NO EMITTER SELECTED";
            return false;
        }

        const float clamped = std::max(emitter->descriptor.lifetimeMin, lifetimeMax);
        if (emitter->descriptor.lifetimeMax == clamped)
            return false;

        emitter->descriptor.lifetimeMax = clamped;
        syncSelectedEmitterModuleParameters(*emitter);
        recompileEmitter(*emitter);
        dirty  = true;
        status = "LIFETIME MAX UPDATED";
        return true;
    }

    bool ParticleEditorSession::setSelectedModuleEnabled(bool enabled, std::string& status)
    {
        ParticleEffectEmitter* emitter = selectedEmitter();
        if (emitter == nullptr || moduleIndex >= emitter->modules.size())
        {
            status = "NO MODULE SELECTED";
            return false;
        }

        gts::particles::ParticleModuleInstance& module = emitter->modules[moduleIndex];
        if (module.enabled == enabled)
            return false;

        module.enabled = enabled;
        recompileEmitter(*emitter);
        dirty  = true;
        status = enabled ? "MODULE ENABLED" : "MODULE DISABLED";
        return true;
    }

    std::pair<float, float>
    ParticleEditorSession::floatParameterBounds(const gts::particles::ParticleModuleInstance&            module,
                                                const gts::particles::ParticleModuleParameterDefinition& field)
    {
        float minimum = field.minValue;
        float maximum = field.maxValue;
        if (field.id == "ringInnerRadius")
            maximum = std::clamp(gts::particles::floatParameter(module, "ringOuterRadius"), minimum, maximum);
        else if (field.id == "ringOuterRadius")
            minimum = std::clamp(gts::particles::floatParameter(module, "ringInnerRadius"), minimum, maximum);
        return {minimum, maximum};
    }

    bool ParticleEditorSession::setSelectedModuleParameter(const std::string&            parameterId,
                                                           std::variant<float, uint32_t> value,
                                                           std::string&                  status)
    {
        auto* emitter = selectedEmitter();
        if (!emitter || moduleIndex >= emitter->modules.size())
        {
            status = "NO MODULE SELECTED";
            return false;
        }

        auto&       module     = emitter->modules[moduleIndex];
        const auto* definition = gts::particles::findParticleModuleDefinition(module.typeId);
        const auto* field      = gts::particles::findParameterDefinition(definition, parameterId);
        auto*       parameter  = gts::particles::findParameter(module, parameterId);
        if (!module.enabled || !field || !parameter || parameter->type != field->type)
        {
            status = "INVALID MODULE PARAMETER";
            return false;
        }
        if (const auto* number = std::get_if<float>(&value))
        {
            const auto [minimum, maximum] = floatParameterBounds(module, *field);
            if (field->type != gts::particles::ParticleModuleParameterType::Float || !std::isfinite(*number) ||
                *number < minimum || *number > maximum)
            {
                status = field->label + " OUT OF RANGE";
                return false;
            }
            if (parameter->floatValue == *number)
                return false;
            parameter->floatValue = *number;
        }
        else
        {
            const auto option = std::get<uint32_t>(value);
            if (field->type != gts::particles::ParticleModuleParameterType::Enum ||
                std::ranges::find(field->enumOptions, option, &gts::particles::ParticleModuleEnumOption::value) ==
                    field->enumOptions.end())
            {
                status = "INVALID " + field->label + " OPTION";
                return false;
            }
            if (parameter->uintValue == option)
                return false;
            parameter->uintValue = option;
        }
        recompileEmitter(*emitter);
        dirty  = true;
        status = field->label + " UPDATED";
        return true;
    }

    ParticleEffectEmitter* ParticleEditorSession::selectedEmitter()
    {
        if (!loaded || emitterIndex >= currentAsset.emitters.size())
            return nullptr;
        return &currentAsset.emitters[emitterIndex];
    }

    const ParticleEffectEmitter* ParticleEditorSession::selectedEmitter() const
    {
        if (!loaded || emitterIndex >= currentAsset.emitters.size())
            return nullptr;
        return &currentAsset.emitters[emitterIndex];
    }

    const gts::particles::ParticleModuleInstance* ParticleEditorSession::selectedModule() const
    {
        const ParticleEffectEmitter* emitter = selectedEmitter();
        if (emitter == nullptr || moduleIndex >= emitter->modules.size())
            return nullptr;
        return &emitter->modules[moduleIndex];
    }

    void ParticleEditorSession::clampSelection()
    {
        if (!loaded || currentAsset.emitters.empty())
        {
            emitterIndex = 0;
            moduleIndex  = 0;
            return;
        }

        emitterIndex                         = std::min(emitterIndex, currentAsset.emitters.size() - 1);
        const ParticleEffectEmitter& emitter = currentAsset.emitters[emitterIndex];
        if (emitter.modules.empty())
            moduleIndex = 0;
        else
            moduleIndex = std::min(moduleIndex, emitter.modules.size() - 1);
    }

    std::string ParticleEditorSession::title() const
    {
        if (!loaded)
            return "No Effect";
        if (!currentAsset.metadata.name.empty())
            return toolui::compact(currentAsset.metadata.name, 36);
        return toolui::compact(toolui::stemName(currentPath), 36);
    }

    void ParticleEditorSession::recompileEmitter(ParticleEffectEmitter& emitter)
    {
        gts::particles::migrateParticleEmitterModules(emitter.modules, emitter.descriptor);
        gts::particles::syncParticleGraphWithModules(emitter);
        emitter.compiledProgram = gts::particles::compileParticleEffectEmitter(emitter);
        if (emitter.compiledProgram.valid)
            emitter.descriptor = emitter.compiledProgram.runtimeDescriptor;
        emitter.descriptor.schemaVersion = CurrentParticleEmitterSchemaVersion;
    }

    void ParticleEditorSession::syncSelectedEmitterModuleParameters(ParticleEffectEmitter& emitter)
    {
        for (gts::particles::ParticleModuleInstance& module : emitter.modules)
        {
            if (module.typeId == "spawn.basic")
            {
                gts::particles::setBoolParameter(module, "emitterEnabled", emitter.descriptor.enabled);
                gts::particles::setFloatParameter(module, "emissionRate", emitter.descriptor.emissionRate);
                gts::particles::setUIntParameter(module, "maxParticles", emitter.descriptor.maxParticles);
            }
            else if (module.typeId == "lifetime.basic")
            {
                gts::particles::setFloatParameter(module, "lifetimeMin", emitter.descriptor.lifetimeMin);
                gts::particles::setFloatParameter(module, "lifetimeMax", emitter.descriptor.lifetimeMax);
            }
        }
    }
} // namespace gts::tools
