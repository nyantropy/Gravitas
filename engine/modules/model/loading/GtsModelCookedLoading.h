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
std::optional<GtsCookedModel>
loadGtsCookedModel(const std::filesystem::path& path, bool allowStatic, std::vector<GtsModelDiagnostic>& diagnostics);
