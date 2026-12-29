#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <utility>
#include <vector>

#include "GraphicsConstants.h"
#include "RenderCommand.h"

struct GtsModelFrameData;
struct VulkanModelFrame;
class RenderResourceManager;

// Adapts already-extracted static draws to the existing static command/batch path.
// Called only after the current frame fence. Geometry belongs to MeshManager.
class VulkanModelStaticDraws
{
    public:
    explicit VulkanModelStaticDraws(RenderResourceManager& resources);
    void append(const GtsModelFrameData&          frame,
                uint32_t                          frameIndex,
                const std::vector<RenderCommand>& scene,
                VulkanModelFrame&                 output);

    private:
    struct Placement;
    std::vector<RenderCommand>                                                                   pending;
    RenderResourceManager&                                                                       resources;
    std::map<std::pair<const void*, uint32_t>, std::shared_ptr<Placement>>                       placements;
    std::array<std::vector<std::shared_ptr<Placement>>, GraphicsConstants::MAX_FRAMES_IN_FLIGHT> frames;
};
