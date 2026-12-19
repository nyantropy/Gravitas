#include "ParticleProgramCompiler.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include "ParticleGraphAuthoring.h"
#include "ParticleGraphDiagnostics.h"

namespace gts::particles
{
    ParticleCompiledParticleProgram compileParticleEffectEmitter(const ParticleEffectEmitter& emitter)
    {
        ParticleCompiledParticleProgram program;
        program.schemaVersion                   = CurrentParticleProgramSchemaVersion;
        program.backend                         = ParticleProgramBackend::CpuDescriptor;
        program.runtimeDescriptor               = emitter.descriptor;
        program.runtimeDescriptor.schemaVersion = CurrentParticleEmitterSchemaVersion;
        const bool graphValid                   = validateParticleEffectGraph(emitter, &program.diagnostics);

        uint32_t                            deadNodesEliminated = 0;
        std::vector<ParticleModuleInstance> modules;
        modules.reserve(emitter.modules.size());
        const auto appendCompletedModule = [&](const ParticleModuleInstance& module)
        {
            ParticleModuleInstance completed = module;
            completeModuleParameters(completed);
            if (!completed.enabled)
                deadNodesEliminated += 1;
            modules.push_back(std::move(completed));
        };
        if (!emitter.graph.nodes.empty())
        {
            for (const ParticleGraphNode& node : emitter.graph.nodes)
            {
                const ParticleModuleInstance* module = findParticleGraphModule(emitter, node.moduleStableId);
                if (module == nullptr)
                {
                    deadNodesEliminated += 1;
                    continue;
                }
                appendCompletedModule(*module);
            }
            for (const ParticleModuleInstance& module : emitter.modules)
            {
                if (std::none_of(modules.begin(),
                                 modules.end(),
                                 [&](const ParticleModuleInstance& candidate)
                                 {
                                     return candidate.stableId == module.stableId;
                                 }))
                    deadNodesEliminated += 1;
            }
        }
        else
        {
            for (const ParticleModuleInstance& module : emitter.modules)
                appendCompletedModule(module);
        }
        if (modules.empty())
            addGraphDiagnostic(&program.diagnostics,
                               ParticleModuleGraphDiagnosticSeverity::Error,
                               "compiled particle program has no modules");

        const std::vector<const ParticleModuleInstance*> executionPlan = buildParticleModuleExecutionPlan(modules);
        std::vector<ParticleModuleInstance>              orderedModules;
        orderedModules.reserve(executionPlan.size());
        program.modules.reserve(executionPlan.size());
        for (const ParticleModuleInstance* module : executionPlan)
        {
            if (module == nullptr)
                continue;
            orderedModules.push_back(*module);
            ParticleCompiledModule record;
            record.stableId       = module->stableId;
            record.typeId         = module->typeId;
            record.displayName    = module->displayName;
            record.enabled        = module->enabled;
            record.parameterCount = static_cast<uint32_t>(module->parameters.size());
            if (const ParticleModuleDefinition* definition = findParticleModuleDefinition(module->typeId))
            {
                record.displayName       = record.displayName.empty() ? definition->displayName : record.displayName;
                record.executionStage    = definition->executionStage;
                record.executionCategory = definition->executionCategory;
                record.inputCount        = static_cast<uint32_t>(definition->inputs.size());
                record.outputCount       = static_cast<uint32_t>(definition->outputs.size());
                record.dependencyCount   = static_cast<uint32_t>(definition->dependencies.size());
            }
            program.modules.push_back(std::move(record));
            for (const ParticleModuleParameter& parameter : module->parameters)
            {
                switch (parameter.type)
                {
                case ParticleModuleParameterType::Float:
                case ParticleModuleParameterType::UInt:
                case ParticleModuleParameterType::Bool:
                case ParticleModuleParameterType::Enum:
                case ParticleModuleParameterType::String:
                    program.staticParametersEvaluated += 1;
                    break;
                case ParticleModuleParameterType::FloatCurve:
                    if (!parameter.floatCurveValue.empty())
                        program.curvesBaked += 1;
                    break;
                case ParticleModuleParameterType::ColorGradient:
                    if (!parameter.colorGradientValue.empty())
                        program.curvesBaked += 1;
                    break;
                case ParticleModuleParameterType::BurstTimeline:
                    if (!parameter.burstTimelineValue.empty())
                        program.curvesBaked += 1;
                    break;
                }
            }
        }
        if (!orderedModules.empty())
            applyParticleModulesToEmitterDescriptor(orderedModules, program.runtimeDescriptor);

        program.deadNodesEliminated    = deadNodesEliminated;
        std::array<bool, 4> usedStages = {false, false, false, false};
        uint32_t            stageCount = 0;
        for (const ParticleCompiledModule& module : program.modules)
        {
            const uint32_t stage = std::min<uint32_t>(executionStageOrder(module.executionStage),
                                                      static_cast<uint32_t>(usedStages.size() - 1));
            if (!usedStages[stage])
            {
                usedStages[stage] = true;
                stageCount += 1;
            }
        }
        program.modulesFused =
            program.modules.size() <= stageCount ? 0u : static_cast<uint32_t>(program.modules.size() - stageCount);
        program.valid = graphValid && !graphDiagnosticsHaveErrors(program.diagnostics);
        return program;
    }

    void compileParticleEffectAsset(ParticleEffectAsset& asset)
    {
        for (ParticleEffectEmitter& emitter : asset.emitters)
        {
            syncParticleGraphWithModules(emitter);
            emitter.compiledProgram = compileParticleEffectEmitter(emitter);
            if (emitter.compiledProgram.valid)
                emitter.descriptor = emitter.compiledProgram.runtimeDescriptor;
        }
    }

    const ParticleEmitterComponent& compiledParticleRuntimeDescriptor(const ParticleEffectEmitter& emitter)
    {
        return emitter.compiledProgram.valid ? emitter.compiledProgram.runtimeDescriptor : emitter.descriptor;
    }
} // namespace gts::particles
