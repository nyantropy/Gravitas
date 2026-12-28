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

} // namespace gts::particles
