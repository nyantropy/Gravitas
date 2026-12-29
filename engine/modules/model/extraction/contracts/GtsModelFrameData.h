#pragma once

#include <memory>
#include <vector>
#include <cstdint>
#include "GlmConfig.h"
#include "ResourceTypes.h"
#include "MaterialTypes.h"
#include "Appearance.h"
#include "GtsClothDeformation.h"

class GtsRealizedGeometry;
struct GtsSkinPalette;

// Immutable frame values. Geometry is an aliasing reference into the shared
// realization; occurrenceOwner is an opaque lifetime/identity, never sampled by a backend.
struct GtsModelDraw
{
    std::shared_ptr<const void>                occurrenceOwner;
    uint32_t                                   occurrenceIndex = 0;
    std::shared_ptr<const GtsRealizedGeometry> geometry;
    uint32_t                                   primitiveIndex = 0;
    MaterialFrameState                         material;
    glm::mat4                                  worldFromGeometry{1};
    glm::vec4                                  tint{1.0f};
    float                                      cameraDepth = 0;
    bool cameraVisible = true;
    uint32_t shadowFaces = 0;
    // All primitives of a single mesh occurrence share this frame's immutable sample.
    std::shared_ptr<const std::vector<float>> morphWeights;
    gts::assets::MaterialColorSource colorSource = gts::assets::MaterialColorSource::Combined;
};

struct GtsSkinnedDraw : GtsModelDraw
{
    uint32_t                              paletteSlot = 0;
    std::shared_ptr<const GtsSkinPalette> palette;
    std::shared_ptr<const GtsClothDeformation> cloth;
};

struct GtsModelFrameData
{
    view_id_type                cameraViewID = 0;
    std::vector<GtsModelDraw>   staticDraws;
    std::vector<GtsSkinnedDraw> skinnedDraws;
};
