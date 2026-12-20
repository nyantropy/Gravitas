#include "GtsModelDiagnostic.h"

#include <algorithm>

bool hasGtsModelDiagnosticSeverity(std::span<const GtsModelDiagnostic> diagnostics, GtsModelDiagnosticSeverity severity)
{
    return std::any_of(diagnostics.begin(),
                       diagnostics.end(),
                       [severity](const auto& diagnostic)
                       {
                           return diagnostic.severity == severity;
                       });
}
