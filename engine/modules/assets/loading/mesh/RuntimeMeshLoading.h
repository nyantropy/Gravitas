#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "AssetTypes.h"
#include "GtsModelDiagnostic.h"

namespace gts::rendering
{
    // cpu loading phase shared by runtime resource creation and headless tests
    // basically this loads the cooked asset if it is available, if not, we cook it by hauling it through the whole
    // pipeline
    // Source fallback prepares the mesh in memory; it does not publish cooked files.
    std::filesystem::path resolveRuntimeMeshPath(const std::filesystem::path& requestedPath);
    MeshAssetData         loadRuntimeMeshAsset(const std::filesystem::path&     requestedPath,
                                               std::vector<GtsModelDiagnostic>& diagnostics);
} // namespace gts::rendering
