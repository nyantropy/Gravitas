#include "ParticleModuleAuthoring.h"
#include "ParticleGraphDiagnostics.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <sstream>
#include <utility>

namespace gts::particles
{
    ParticleModuleParameter makeDefaultParameter(const ParticleModuleParameterDefinition& definition)
    {
        ParticleModuleParameter parameter;
        parameter.id                 = definition.id;
        parameter.type               = definition.type;
        parameter.floatValue         = definition.defaultFloat;
        parameter.uintValue          = definition.defaultUInt;
        parameter.boolValue          = definition.defaultBool;
        parameter.stringValue        = definition.defaultString;
        parameter.floatCurveValue    = definition.defaultFloatCurve;
        parameter.colorGradientValue = definition.defaultColorGradient;
        parameter.burstTimelineValue = definition.defaultBursts;
        return parameter;
    }

    ParticleModuleInstance makeDefaultModuleInstance(const ParticleModuleDefinition& definition)
    {
        ParticleModuleInstance module;
        module.stableId    = definition.category;
        module.typeId      = definition.typeId;
        module.displayName = definition.displayName;
        module.version     = definition.version;
        module.enabled     = true;
        module.parameters.reserve(definition.parameters.size());
        for (const ParticleModuleParameterDefinition& parameterDefinition : definition.parameters)
            module.parameters.push_back(makeDefaultParameter(parameterDefinition));
        return module;
    }

    ParticleModuleParameter* findParameter(ParticleModuleInstance& module, const std::string& id)
    {
        const auto it = std::find_if(module.parameters.begin(),
                                     module.parameters.end(),
                                     [&](const ParticleModuleParameter& parameter)
                                     {
                                         return parameter.id == id;
                                     });
        return it == module.parameters.end() ? nullptr : &*it;
    }

    const ParticleModuleParameter* findParameter(const ParticleModuleInstance& module, const std::string& id)
    {
        const auto it = std::find_if(module.parameters.begin(),
                                     module.parameters.end(),
                                     [&](const ParticleModuleParameter& parameter)
                                     {
                                         return parameter.id == id;
                                     });
        return it == module.parameters.end() ? nullptr : &*it;
    }

    void setFloatParameter(ParticleModuleInstance& module, const std::string& id, float value)
    {
        if (ParticleModuleParameter* parameter = findParameter(module, id))
            parameter->floatValue = value;
    }

    void setUIntParameter(ParticleModuleInstance& module, const std::string& id, uint32_t value)
    {
        if (ParticleModuleParameter* parameter = findParameter(module, id))
            parameter->uintValue = value;
    }

    void setBoolParameter(ParticleModuleInstance& module, const std::string& id, bool value)
    {
        if (ParticleModuleParameter* parameter = findParameter(module, id))
            parameter->boolValue = value;
    }

    void setStringParameter(ParticleModuleInstance& module, const std::string& id, const std::string& value)
    {
        if (ParticleModuleParameter* parameter = findParameter(module, id))
            parameter->stringValue = value;
    }

    void setFloatCurveParameter(ParticleModuleInstance& module, const std::string& id, const ParticleFloatCurve& value)
    {
        if (ParticleModuleParameter* parameter = findParameter(module, id))
            parameter->floatCurveValue = value;
    }

    void
    setColorGradientParameter(ParticleModuleInstance& module, const std::string& id, const ParticleColorCurve& value)
    {
        if (ParticleModuleParameter* parameter = findParameter(module, id))
            parameter->colorGradientValue = value;
    }

    void setBurstTimelineParameter(ParticleModuleInstance&           module,
                                   const std::string&                id,
                                   const std::vector<ParticleBurst>& value)
    {
        if (ParticleModuleParameter* parameter = findParameter(module, id))
            parameter->burstTimelineValue = value;
    }

    float floatParameter(const ParticleModuleInstance& module, const std::string& id, float fallback)
    {
        const ParticleModuleParameter* parameter = findParameter(module, id);
        return parameter == nullptr ? fallback : parameter->floatValue;
    }

    uint32_t uintParameter(const ParticleModuleInstance& module, const std::string& id, uint32_t fallback)
    {
        const ParticleModuleParameter* parameter = findParameter(module, id);
        return parameter == nullptr ? fallback : parameter->uintValue;
    }

    bool boolParameter(const ParticleModuleInstance& module, const std::string& id, bool fallback)
    {
        const ParticleModuleParameter* parameter = findParameter(module, id);
        return parameter == nullptr ? fallback : parameter->boolValue;
    }

    std::string
    stringParameter(const ParticleModuleInstance& module, const std::string& id, const std::string& fallback)
    {
        const ParticleModuleParameter* parameter = findParameter(module, id);
        return parameter == nullptr ? fallback : parameter->stringValue;
    }

    ParticleFloatCurve
    floatCurveParameter(const ParticleModuleInstance& module, const std::string& id, const ParticleFloatCurve& fallback)
    {
        const ParticleModuleParameter* parameter = findParameter(module, id);
        return parameter == nullptr ? fallback : parameter->floatCurveValue;
    }

    ParticleColorCurve colorGradientParameter(const ParticleModuleInstance& module,
                                              const std::string&            id,
                                              const ParticleColorCurve&     fallback)
    {
        const ParticleModuleParameter* parameter = findParameter(module, id);
        return parameter == nullptr ? fallback : parameter->colorGradientValue;
    }

    std::vector<ParticleBurst> burstTimelineParameter(const ParticleModuleInstance&     module,
                                                      const std::string&                id,
                                                      const std::vector<ParticleBurst>& fallback)
    {
        const ParticleModuleParameter* parameter = findParameter(module, id);
        return parameter == nullptr ? fallback : parameter->burstTimelineValue;
    }

    void completeModuleParameters(ParticleModuleInstance& module)
    {
        const ParticleModuleDefinition* definition = findParticleModuleDefinition(module.typeId);
        if (definition == nullptr)
            return;

        const uint32_t sourceVersion = module.version == 0 ? V1ParticleModuleSchemaVersion : module.version;
        if (module.stableId.empty())
            module.stableId = definition->category;
        if (module.displayName.empty())
            module.displayName = definition->displayName;

        std::vector<ParticleModuleParameter> migratedParameters;
        migratedParameters.reserve(definition->parameters.size());
        for (const ParticleModuleParameterDefinition& parameterDefinition : definition->parameters)
        {
            ParticleModuleParameter* parameter = findParameter(module, parameterDefinition.id);
            if (parameter == nullptr)
            {
                ParticleModuleParameter migrated = makeDefaultParameter(parameterDefinition);
                if (sourceVersion < CurrentParticleModuleSchemaVersion && module.typeId == "color.basic" &&
                    parameterDefinition.id == "colorOverLifetime")
                {
                    migrated.colorGradientValue = {{0.0f,
                                                    {floatParameter(module, "baseTintR", 1.0f),
                                                     floatParameter(module, "baseTintG", 1.0f),
                                                     floatParameter(module, "baseTintB", 1.0f),
                                                     floatParameter(module, "baseTintA", 1.0f)}},
                                                   {1.0f,
                                                    {floatParameter(module, "baseTintR", 1.0f),
                                                     floatParameter(module, "baseTintG", 1.0f),
                                                     floatParameter(module, "baseTintB", 1.0f),
                                                     floatParameter(module, "baseTintA", 1.0f)}}};
                }
                else if (sourceVersion < CurrentParticleModuleSchemaVersion && module.typeId == "color.basic" &&
                         parameterDefinition.id == "alphaOverLifetime")
                {
                    const float alphaPeak    = std::clamp(floatParameter(module, "alphaPeak", 1.0f), 0.0f, 1.0f);
                    migrated.floatCurveValue = {{0.0f, 0.0f}, {0.2f, alphaPeak}, {0.8f, alphaPeak}, {1.0f, 0.0f}};
                }
                else if (sourceVersion < CurrentParticleModuleSchemaVersion && module.typeId == "size.basic" &&
                         parameterDefinition.id == "sizeOverLifetime")
                {
                    migrated.floatCurveValue = {{0.0f, std::max(0.001f, floatParameter(module, "sizeStart", 0.35f))},
                                                {1.0f, std::max(0.001f, floatParameter(module, "sizeEnd", 0.75f))}};
                }
                else if (sourceVersion < CurrentParticleModuleSchemaVersion && module.typeId == "bursts.basic" &&
                         parameterDefinition.id == "bursts")
                {
                    if (boolParameter(module, "burstEnabled", false))
                    {
                        ParticleBurst burst;
                        burst.time     = std::max(0.0f, floatParameter(module, "burstTime", 0.0f));
                        burst.countMin = uintParameter(module, "burstCountMin", 0u);
                        burst.countMax =
                            std::max(burst.countMin, uintParameter(module, "burstCountMax", burst.countMin));
                        burst.repeatInterval = std::max(0.0f, floatParameter(module, "repeatInterval", 0.0f));
                        burst.repeatCount    = uintParameter(module, "repeatCount", 0u);
                        migrated.burstTimelineValue.push_back(burst);
                    }
                }
                migratedParameters.push_back(std::move(migrated));
                continue;
            }

            parameter->type = parameterDefinition.type;
            migratedParameters.push_back(*parameter);
        }

        module.parameters = std::move(migratedParameters);
        if (module.version <= definition->version)
            module.version = definition->version;
    }
} // namespace gts::particles
