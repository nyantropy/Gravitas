#include "ParticleEditorSession.h"
#include "ParticleGraphAuthoring.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>
#include <system_error>
#include <variant>
#include "GtsPaths.h"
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
        return loaded && (!revision || history.dirty());
    }

    bool ParticleEditorSession::canUndo(bool redo) const
    {
        return history.pending(redo) != nullptr;
    }

    bool ParticleEditorSession::undo(bool redo)
    {
        if (!canUndo(redo))
            return false;
        auto& snapshot = history.advance(redo);
        std::swap(currentAsset, snapshot.effect);
        std::swap(emitterIndex, snapshot.emitter);
        std::swap(moduleIndex, snapshot.module);
        return true;
    }

    bool ParticleEditorSession::isPlaying() const
    {
        return !playbackPaused;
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

    bool ParticleEditorSession::open(const std::string& path, std::string& status)
    {
        if (path.empty())
            return false;

        std::string                   target;
        std::optional<SourceRevision> observed;
        try
        {
            target   = std::filesystem::canonical(path).generic_string();
            observed = sourceRevision(target);
        }
        catch (const std::exception& failure)
        {
            status = failure.what();
            return false;
        }
        ParticleEffectAsset loadedAsset;
        if (!gts::particles::loadParticleEffectAsset(target, loadedAsset, &status))
        {
            status = "OPEN PARTICLE EFFECT FAILED - " + status;
            return false;
        }

        currentAsset      = std::move(loadedAsset);
        currentPath       = std::move(target);
        revision          = observed;
        loaded            = true;
        history           = {};
        playbackPaused    = false;
        playbackTimeScale = 1.0f;
        emitterIndex      = 0;
        moduleIndex       = 0;
        status            = "OPENED " + toolui::fileName(path);
        return true;
    }

    std::filesystem::path ParticleEditorSession::projectDirectory()
    {
        return GtsPaths::getProjectRoot() / "resources/particles";
    }

    void ParticleEditorSession::create(const std::filesystem::path& path, const std::string& name)
    {
        currentAsset.metadata.name = name;
        auto& emitter              = currentAsset.emitters.emplace_back();
        emitter.modules            = gts::particles::buildModulesFromEmitterDescriptor({});
        compileNewEmitter(emitter);
        currentPath = path.generic_string();
        loaded      = true;
    }

    bool ParticleEditorSession::saveAs(std::string name, std::string& status)
    {
        if (!loaded)
        {
            status = "NO PARTICLE EFFECT SELECTED";
            return false;
        }
        if (name.ends_with(".json"))
            name.resize(name.size() - 5);
        if (name.empty() || name.front() == ' ' || name.back() == ' ' ||
            name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_- ") !=
                std::string::npos)
        {
            status = "USE LETTERS, NUMBERS, SPACES, - OR _ FOR THE EFFECT NAME";
            return false;
        }

        const auto      path = projectDirectory() / (name + ".json");
        std::error_code error;
        const auto      file = std::filesystem::symlink_status(path, error);
        if (file.type() != std::filesystem::file_type::not_found)
        {
            status = error ? "CANNOT CHECK PARTICLE FILE" : "EFFECT ALREADY EXISTS";
            return false;
        }

        auto copy          = currentAsset;
        copy.metadata.name = name;
        if (!writeAsset(path.generic_string(), std::move(copy), status))
            return false;
        history = {};
        return true;
    }

    bool ParticleEditorSession::editable() const
    {
        const auto relative = std::filesystem::path(currentPath).lexically_relative(projectDirectory());
        return !relative.empty() && *relative.begin() != "..";
    }

    bool ParticleEditorSession::save(std::string& status)
    {
        if (!loaded || currentPath.empty())
        {
            status = "NO PARTICLE EFFECT SELECTED";
            return false;
        }

        if (!editable())
        {
            status = "Runtime effect. Use Save as to create a project copy.";
            return false;
        }
        return writeAsset(currentPath, currentAsset, status);
    }

    bool ParticleEditorSession::writeAsset(std::string path, ParticleEffectAsset saveAsset, std::string& status)
    {
        if (saveAsset.metadata.name.empty())
            saveAsset.metadata.name = std::filesystem::path(path).stem().string();

        try
        {
            const auto target = std::filesystem::weakly_canonical(path).generic_string();
            if (target != path)
                throw std::runtime_error("Effect destination changed. Reload before saving " + path);
            PendingSave save(target, path == currentPath ? revision : std::nullopt);
            if (!gts::particles::saveParticleEffectAsset(save.stagingPath().generic_string(), saveAsset))
                throw std::runtime_error("Cannot save particle effect " + path);
            revision = save.publish();
            path     = target;
        }
        catch (const std::exception& failure)
        {
            status = failure.what();
            return false;
        }

        currentAsset = std::move(saveAsset);
        currentPath  = std::move(path);
        loaded       = true;
        history.markSaved();
        status = "SAVED " + toolui::fileName(currentPath);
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
        const bool        changed      = open(pathToReload, status);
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

    bool ParticleEditorSession::addEmitter(const std::string& name, bool duplicate, std::string& status)
    {
        if (!loaded || (duplicate && !selectedEmitter()))
            return false;

        auto&                 emitters = currentAsset.emitters;
        ParticleEffectEmitter emitter;
        if (duplicate)
            emitter = *selectedEmitter();
        else
            emitter.modules = gts::particles::buildModulesFromEmitterDescriptor({});
        emitter.name  = name;
        size_t number = emitters.size() + 1;
        do
        {
            emitter.stableId = "emitter_" + std::to_string(number++);
        } while (std::ranges::find(emitters, emitter.stableId, &ParticleEffectEmitter::stableId) != emitters.end());
        compileNewEmitter(emitter);
        history.record({currentAsset, emitterIndex, moduleIndex});
        emitters.push_back(std::move(emitter));
        selectEmitter(emitters.size() - 1);
        status = duplicate ? "EMITTER DUPLICATED" : "EMITTER ADDED";
        return true;
    }

    void ParticleEditorSession::renameEmitter(const std::string& name, std::string& status)
    {
        auto* emitter = selectedEmitter();
        if (!emitter || emitter->name == name)
            return;

        history.record({currentAsset, emitterIndex, moduleIndex});
        emitter->name = name;
        status        = "EMITTER RENAMED";
    }

    bool ParticleEditorSession::removeEmitter(std::string& status)
    {
        auto& emitters = currentAsset.emitters;
        if (!selectedEmitter() || emitters.size() <= 1)
        {
            status = "KEEP AT LEAST ONE EMITTER";
            return false;
        }
        history.record({currentAsset, emitterIndex, moduleIndex});
        emitters.erase(emitters.begin() + static_cast<std::ptrdiff_t>(emitterIndex));
        selectEmitter(emitterIndex);
        status = "EMITTER REMOVED";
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

        history.record({currentAsset, emitterIndex, moduleIndex});
        module.enabled           = enabled;
        emitter->compiledProgram = gts::particles::compileParticleEffectEmitter(*emitter);
        status                   = enabled ? "MODULE ENABLED" : "MODULE DISABLED";
        return true;
    }

    std::pair<float, float>
    ParticleEditorSession::floatParameterBounds(const gts::particles::ParticleModuleInstance&            module,
                                                const gts::particles::ParticleModuleParameterDefinition& field)
    {
        float minimum = field.minValue;
        float maximum = field.maxValue;
        if (field.id == "lifetimeMin")
            maximum = std::max(minimum, gts::particles::floatParameter(module, "lifetimeMax"));
        else if (field.id == "lifetimeMax")
        {
            minimum = std::max(minimum, gts::particles::floatParameter(module, "lifetimeMin"));
            maximum = std::max(minimum, maximum);
        }
        else if (field.id == "ringInnerRadius")
            maximum = std::clamp(gts::particles::floatParameter(module, "ringOuterRadius"), minimum, maximum);
        else if (field.id == "ringOuterRadius")
            minimum = std::clamp(gts::particles::floatParameter(module, "ringInnerRadius"), minimum, maximum);
        return {minimum, maximum};
    }

    bool ParticleEditorSession::setModuleParameter(const std::string&                               parameterId,
                                                   std::variant<float, uint32_t, bool, std::string> value,
                                                   std::string&                                     status,
                                                   const std::string&                               moduleType)
    {
        using namespace gts::particles;
        auto* emitter = selectedEmitter();
        if (!emitter)
        {
            status = "NO EMITTER SELECTED";
            return false;
        }

        const bool quick   = !moduleType.empty();
        auto&      modules = emitter->modules;
        const auto target  = quick ? std::ranges::find(modules, moduleType, &ParticleModuleInstance::typeId)
                                   : modules.begin() + std::min(moduleIndex, modules.size());
        if (target == modules.end() || !target->enabled)
        {
            status = quick ? "REQUIRES ENABLED MODULE " + moduleType : "NO MODULE SELECTED";
            return false;
        }
        auto&       module     = *target;
        const auto* definition = gts::particles::findParticleModuleDefinition(module.typeId);
        const auto* field      = gts::particles::findParameterDefinition(definition, parameterId);
        auto*       parameter  = gts::particles::findParameter(module, parameterId);
        if (!field || !parameter || parameter->type != field->type)
        {
            status = "INVALID MODULE PARAMETER";
            return false;
        }
        Snapshot before{currentAsset, emitterIndex, moduleIndex};
        if (const auto* number = std::get_if<float>(&value))
        {
            const auto [minimum, maximum] = floatParameterBounds(module, *field);
            const float next              = quick ? std::clamp(*number, minimum, maximum) : *number;
            if (field->type != ParticleModuleParameterType::Float || !std::isfinite(*number) || next < minimum ||
                next > maximum)
            {
                status = field->label + " OUT OF RANGE";
                return false;
            }
            if (parameter->floatValue == next)
                return false;
            parameter->floatValue = next;
        }
        else if (const auto* enabled = std::get_if<bool>(&value))
        {
            if (field->type != ParticleModuleParameterType::Bool || parameter->boolValue == *enabled)
                return false;
            parameter->boolValue = *enabled;
        }
        else if (const auto* model = std::get_if<std::string>(&value))
        {
            if (field->assetPicker != ParticleModuleAssetPicker::Mesh || parameter->stringValue == *model)
                return false;
            parameter->stringValue = *model;
        }
        else if (field->type == ParticleModuleParameterType::UInt)
        {
            const auto next = std::clamp(std::get<uint32_t>(value),
                                         static_cast<uint32_t>(field->minValue),
                                         static_cast<uint32_t>(field->maxValue));
            if (parameter->uintValue == next)
                return false;
            parameter->uintValue = next;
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
        emitter->compiledProgram = gts::particles::compileParticleEffectEmitter(*emitter);
        history.record(std::move(before));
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

    void ParticleEditorSession::compileNewEmitter(ParticleEffectEmitter& emitter)
    {
        gts::particles::syncParticleGraphWithModules(emitter);
        emitter.compiledProgram = gts::particles::compileParticleEffectEmitter(emitter);
    }
} // namespace gts::tools
