#include "ParticleModuleAuthoring.h"
#include "ParticleGraphDiagnostics.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <sstream>
#include <utility>

namespace gts::particles
{
    bool validateParticleModuleDefinitions(std::vector<ParticleModuleGraphDiagnostic>* diagnostics)
    {
        std::vector<ParticleModuleGraphDiagnostic> localDiagnostics;
        if (diagnostics == nullptr)
            diagnostics = &localDiagnostics;

        const std::vector<ParticleModuleDefinition>& definitions = particleModuleDefinitions();
        std::vector<std::string>                     typeIds;
        for (const ParticleModuleDefinition& definition : definitions)
        {
            if (definition.typeId.empty())
                addGraphDiagnostic(
                    diagnostics, ParticleModuleGraphDiagnosticSeverity::Error, "module definition has empty type id");
            else if (containsString(typeIds, definition.typeId))
                addGraphDiagnostic(diagnostics,
                                   ParticleModuleGraphDiagnosticSeverity::Error,
                                   "module definition type id is duplicated",
                                   definition.typeId);
            typeIds.push_back(definition.typeId);

            std::vector<std::string> parameterIds;
            for (const ParticleModuleParameterDefinition& parameter : definition.parameters)
            {
                if (parameter.id.empty())
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Error,
                                       "module parameter has empty id",
                                       definition.typeId);
                else if (containsString(parameterIds, parameter.id))
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Error,
                                       "module parameter id is duplicated: " + parameter.id,
                                       definition.typeId);
                parameterIds.push_back(parameter.id);
            }

            if (definition.outputs.empty())
                addGraphDiagnostic(diagnostics,
                                   ParticleModuleGraphDiagnosticSeverity::Error,
                                   "module definition has no outputs",
                                   definition.typeId);

            std::vector<std::string> inputIds;
            for (const ParticleModulePort& input : definition.inputs)
            {
                if (input.id.empty())
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Error,
                                       "module input has empty id",
                                       definition.typeId);
                else if (containsString(inputIds, input.id))
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Error,
                                       "module input id is duplicated: " + input.id,
                                       definition.typeId);
                inputIds.push_back(input.id);
            }

            std::vector<std::string> outputIds;
            for (const ParticleModulePort& output : definition.outputs)
            {
                if (output.id.empty())
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Error,
                                       "module output has empty id",
                                       definition.typeId);
                else if (containsString(outputIds, output.id))
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Error,
                                       "module output id is duplicated: " + output.id,
                                       definition.typeId);
                outputIds.push_back(output.id);
            }

            for (const ParticleModuleDependency& dependencyInfo : definition.dependencies)
            {
                const ParticleModuleDefinition* dependencyDefinition =
                    findParticleModuleDefinition(dependencyInfo.typeId);
                if (dependencyDefinition == nullptr)
                {
                    if (dependencyInfo.required)
                        addGraphDiagnostic(diagnostics,
                                           ParticleModuleGraphDiagnosticSeverity::Error,
                                           "required module dependency is unknown: " + dependencyInfo.typeId,
                                           definition.typeId);
                    continue;
                }

                if (!dependencyInfo.outputId.empty() &&
                    findOutputPort(*dependencyDefinition, dependencyInfo.outputId) == nullptr)
                {
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Error,
                                       "module dependency output is unknown: " + dependencyInfo.outputId,
                                       definition.typeId);
                }
                else if (!dependencyInfo.outputId.empty())
                {
                    const ParticleModulePort* dependencyOutput =
                        findOutputPort(*dependencyDefinition, dependencyInfo.outputId);
                    const ParticleModulePort* localInput = findInputPort(definition, dependencyInfo.outputId);
                    if (localInput == nullptr)
                    {
                        addGraphDiagnostic(diagnostics,
                                           ParticleModuleGraphDiagnosticSeverity::Warning,
                                           "module dependency output has no matching stack input: " +
                                               dependencyInfo.outputId,
                                           definition.typeId);
                    }
                    else if (dependencyOutput != nullptr && dependencyOutput->type != localInput->type)
                    {
                        addGraphDiagnostic(diagnostics,
                                           ParticleModuleGraphDiagnosticSeverity::Error,
                                           "module dependency port type mismatch: " + dependencyInfo.outputId,
                                           definition.typeId);
                    }
                }

                if (executionStageOrder(dependencyDefinition->executionStage) >
                    executionStageOrder(definition.executionStage))
                {
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Error,
                                       "module depends on a later execution stage: " + dependencyInfo.typeId,
                                       definition.typeId);
                }
            }
        }

        return !graphDiagnosticsHaveErrors(*diagnostics);
    }

    bool validateParticleModuleStack(const std::vector<ParticleModuleInstance>&  modules,
                                     std::vector<ParticleModuleGraphDiagnostic>* diagnostics)
    {
        std::vector<ParticleModuleGraphDiagnostic> localDiagnostics;
        if (diagnostics == nullptr)
            diagnostics = &localDiagnostics;

        validateParticleModuleDefinitions(diagnostics);

        std::vector<std::string> stableIds;
        std::vector<std::string> typeIds;
        for (const ParticleModuleInstance& module : modules)
        {
            const ParticleModuleDefinition* definition = findParticleModuleDefinition(module.typeId);
            if (module.stableId.empty())
                addGraphDiagnostic(diagnostics,
                                   ParticleModuleGraphDiagnosticSeverity::Error,
                                   "module instance has empty stable id",
                                   module.typeId);
            else if (containsString(stableIds, module.stableId))
                addGraphDiagnostic(diagnostics,
                                   ParticleModuleGraphDiagnosticSeverity::Error,
                                   "module stable id is duplicated",
                                   module.typeId,
                                   module.stableId);
            stableIds.push_back(module.stableId);

            if (definition == nullptr)
            {
                addGraphDiagnostic(diagnostics,
                                   ParticleModuleGraphDiagnosticSeverity::Error,
                                   "module type is not registered",
                                   module.typeId,
                                   module.stableId);
                continue;
            }

            if (containsString(typeIds, module.typeId))
            {
                addGraphDiagnostic(diagnostics,
                                   ParticleModuleGraphDiagnosticSeverity::Error,
                                   "module type is duplicated in stack: " + module.typeId,
                                   module.typeId,
                                   module.stableId);
            }
            typeIds.push_back(module.typeId);

            if (module.parameters.size() != definition->parameters.size())
                addGraphDiagnostic(diagnostics,
                                   ParticleModuleGraphDiagnosticSeverity::Error,
                                   "module parameters are incomplete",
                                   module.typeId,
                                   module.stableId);
            std::vector<std::string> parameterIds;
            for (const ParticleModuleParameter& parameter : module.parameters)
            {
                const auto* field = findParameterDefinition(definition, parameter.id);
                if (!field || field->type != parameter.type)
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Error,
                                       "unknown module parameter or incorrect type: " + parameter.id,
                                       module.typeId,
                                       module.stableId);
                else if (field->type == ParticleModuleParameterType::Enum &&
                         std::ranges::find(field->enumOptions, parameter.uintValue, &ParticleModuleEnumOption::value) ==
                             field->enumOptions.end())
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Error,
                                       "invalid module option: " + parameter.id,
                                       module.typeId,
                                       module.stableId);
                else if (containsString(parameterIds, parameter.id))
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Error,
                                       "module parameter instance id is duplicated: " + parameter.id,
                                       module.typeId,
                                       module.stableId);
                parameterIds.push_back(parameter.id);
            }

            for (const ParticleModuleDependency& dependencyInfo : definition->dependencies)
            {
                const auto dependencyModule = std::find_if(modules.begin(),
                                                           modules.end(),
                                                           [&](const ParticleModuleInstance& candidate)
                                                           {
                                                               return candidate.typeId == dependencyInfo.typeId;
                                                           });
                if (dependencyModule == modules.end())
                {
                    if (dependencyInfo.required)
                    {
                        addGraphDiagnostic(diagnostics,
                                           ParticleModuleGraphDiagnosticSeverity::Error,
                                           "required module dependency is missing: " + dependencyInfo.typeId,
                                           module.typeId,
                                           module.stableId);
                    }
                    continue;
                }

                const ParticleModuleDefinition* dependencyDefinition =
                    findParticleModuleDefinition(dependencyModule->typeId);
                const ParticleModulePort* dependencyOutput =
                    dependencyDefinition == nullptr || dependencyInfo.outputId.empty()
                        ? nullptr
                        : findOutputPort(*dependencyDefinition, dependencyInfo.outputId);
                const ParticleModulePort* localInput =
                    dependencyInfo.outputId.empty() ? nullptr : findInputPort(*definition, dependencyInfo.outputId);

                if (dependencyInfo.required && !dependencyInfo.outputId.empty() && dependencyOutput == nullptr)
                {
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Error,
                                       "required module dependency output is missing: " + dependencyInfo.outputId,
                                       module.typeId,
                                       module.stableId);
                }
                if (dependencyInfo.required && dependencyOutput != nullptr && localInput == nullptr)
                {
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Error,
                                       "required module input is missing: " + dependencyInfo.outputId,
                                       module.typeId,
                                       module.stableId);
                }
                if (dependencyOutput != nullptr && localInput != nullptr && dependencyOutput->type != localInput->type)
                {
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Error,
                                       "required module dependency port type mismatch: " + dependencyInfo.outputId,
                                       module.typeId,
                                       module.stableId);
                }
                if (dependencyInfo.required && !dependencyModule->enabled)
                {
                    addGraphDiagnostic(diagnostics,
                                       ParticleModuleGraphDiagnosticSeverity::Warning,
                                       "dependency is disabled; default module output will be used: " +
                                           dependencyInfo.typeId,
                                       module.typeId,
                                       module.stableId);
                }
            }
        }

        return !graphDiagnosticsHaveErrors(*diagnostics);
    }

    std::vector<const ParticleModuleInstance*>
    buildParticleModuleExecutionPlan(const std::vector<ParticleModuleInstance>& modules)
    {
        std::vector<const ParticleModuleInstance*> plan;
        plan.reserve(modules.size());
        for (const ParticleModuleInstance& module : modules)
            plan.push_back(&module);

        std::stable_sort(plan.begin(),
                         plan.end(),
                         [](const ParticleModuleInstance* lhs, const ParticleModuleInstance* rhs)
                         {
                             const ParticleModuleDefinition* lhsDefinition = findParticleModuleDefinition(lhs->typeId);
                             const ParticleModuleDefinition* rhsDefinition = findParticleModuleDefinition(rhs->typeId);
                             const uint32_t lhsStage = lhsDefinition == nullptr
                                                           ? executionStageOrder(ParticleModuleExecutionStage::Update)
                                                           : executionStageOrder(lhsDefinition->executionStage);
                             const uint32_t rhsStage = rhsDefinition == nullptr
                                                           ? executionStageOrder(ParticleModuleExecutionStage::Update)
                                                           : executionStageOrder(rhsDefinition->executionStage);
                             return lhsStage < rhsStage;
                         });
        return plan;
    }
} // namespace gts::particles
