#pragma once

#include <vector>

#include "ColliderShape.h"

class ECSWorld;

namespace gts::assets
{
    struct AssetManifest;

    std::vector<physics::ColliderShape>
    resolveAssetColliders(ECSWorld& world, const AssetManifest& manifest, std::vector<physics::ColliderShape> shapes);
} // namespace gts::assets
