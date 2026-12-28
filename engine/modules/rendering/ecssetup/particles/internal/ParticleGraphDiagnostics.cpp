#include "ParticleModuleAuthoring.h"
#include "ParticleGraphDiagnostics.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <sstream>
#include <utility>

namespace gts::particles
{
    bool graphDiagnosticsHaveErrors(const std::vector<ParticleModuleGraphDiagnostic>& diagnostics)
    {
        for (const ParticleModuleGraphDiagnostic& diagnostic : diagnostics)
        {
            if (diagnostic.severity == ParticleModuleGraphDiagnosticSeverity::Error)
                return true;
        }
        return false;
    }

    void addGraphDiagnostic(std::vector<ParticleModuleGraphDiagnostic>* diagnostics,
                            ParticleModuleGraphDiagnosticSeverity       severity,
                            const std::string&                          message,
                            const std::string&                          moduleTypeId,
                            const std::string&                          moduleStableId)
    {
        if (diagnostics == nullptr)
            return;

        diagnostics->push_back({severity, moduleStableId, moduleTypeId, message});
    }

    bool containsString(const std::vector<std::string>& values, const std::string& value)
    {
        return std::find(values.begin(), values.end(), value) != values.end();
    }
} // namespace gts::particles
