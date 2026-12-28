#pragma once

#include <filesystem>
#include <optional>
#include <variant>
#include <vector>

#include "GtsModelImportBundle.h"
#include "GtsPreparedModelDefinition.h"
#include "GtsModelDiagnostic.h"

using GtsCookedModel = std::variant<GtsPreparedModelDefinition, GtsModelImportBundle>;

// An empty result without an error means a static artifact was skipped.
// Selection now happens before loading. Every failure reports a diagnostic.
std::optional<GtsCookedModel> loadGtsCookedModel(const std::filesystem::path&     path,
                                                 std::vector<GtsModelDiagnostic>& diagnostics);
