#pragma once

#include <filesystem>
#include <vector>

#include "ColliderShape.h"

class ECSWorld;

namespace gts::assets
{
    struct AssetManifest;
    struct AssetManifestBounds;

    AssetManifestBounds collisionMeshBounds(const AssetManifest& manifest, const std::filesystem::path& resources);

    std::vector<physics::ColliderShape>
    resolveAssetColliders(ECSWorld& world, const AssetManifest& manifest, std::vector<physics::ColliderShape> shapes);
} // namespace gts::assets
