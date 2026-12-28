#pragma once

#include "ParticleModuleAuthoring.h"

namespace gts::particles
{
    bool graphDiagnosticsHaveErrors(const std::vector<ParticleModuleGraphDiagnostic>& diagnostics);

    void addGraphDiagnostic(std::vector<ParticleModuleGraphDiagnostic>* diagnostics,
                            ParticleModuleGraphDiagnosticSeverity       severity,
                            const std::string&                          message,
                            const std::string&                          moduleTypeId   = {},
                            const std::string&                          moduleStableId = {});

    bool containsString(const std::vector<std::string>& values, const std::string& value);
} // namespace gts::particles
