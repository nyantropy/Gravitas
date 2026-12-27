#pragma once

#include <span>

#include "ClothBinding.h"

struct GtsModelAsset;

namespace gts::rendering
{
    void prepareCloth(GtsModelAsset& model, std::span<const assets::ClothBinding> bindings);
}
