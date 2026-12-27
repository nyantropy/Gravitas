#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "AssetTypes.h"
#include "GlmConfig.h"

struct GtsModelCloth;

struct GtsClothDeformation
{
    std::shared_ptr<const GtsModelCloth> garment;
    uint32_t                             firstParticle;
    // Model-space xyz and a flag indicating movement from the animated target.
    std::vector<glm::vec4>      particles;
    gts::rendering::AssetBounds bounds;
};
