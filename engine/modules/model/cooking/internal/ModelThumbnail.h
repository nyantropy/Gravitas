#pragma once

#include <cstdint>
#include <optional>
#include "TextureCooker.h"

struct GtsModelAsset;

namespace gts::rendering
{
    TextureCookInput
    modelThumbnail(const GtsModelAsset& model, std::optional<uint32_t> collisionMesh, AssetBounds& bounds);
}
