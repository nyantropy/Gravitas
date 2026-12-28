#include "ParticleProgramCompiler.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include "ParticleGraphAuthoring.h"
#include "ParticleGraphDiagnostics.h"
#include "ParticleModuleExecution.h"

namespace gts::particles
{
    ParticleCompiledParticleProgram compileParticleEffectEmitter(const ParticleEffectEmitter& emitter)
    {
        ParticleCompiledParticleProgram program;
        program.runtimeDescriptor.localSpace = emitter.localSpace;
        program.runtimeDescriptor.flipbook   = emitter.flipbook;
        const bool graphValid                = validateParticleEffectGraph(emitter, &program.diagnostics);

        std::vector<const ParticleModuleInstance*> executionPlan;
        executionPlan.reserve(emitter.modules.size());
        for (const ParticleGraphNode& node : emitter.graph.nodes)
        {
            const auto* module = findParticleGraphModule(emitter, node.moduleStableId);
            if (!module)
                continue;
            if (!module->enabled)
                ++program.deadNodesEliminated;
            executionPlan.push_back(module);
        }
        if (executionPlan.size() < emitter.modules.size())
            program.deadNodesEliminated += static_cast<uint32_t>(emitter.modules.size() - executionPlan.size());
        if (executionPlan.empty())
            addGraphDiagnostic(&program.diagnostics,
                               ParticleModuleGraphDiagnosticSeverity::Error,
                               "compiled particle program has no modules");

        orderParticleModules(executionPlan);
        applyParticleModuleExecutionPlan(executionPlan, program.runtimeDescriptor);
        program.modules.reserve(executionPlan.size());
        for (const ParticleModuleInstance* module : executionPlan)
        {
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
        for (auto& emitter : asset.emitters)
            emitter.compiledProgram = compileParticleEffectEmitter(emitter);
    }
} // namespace gts::particles
