#include "GtsRealizedGeometry.h"
#pragma once
#include <array>
#include "GraphicsConstants.h"
#include <map>
#include "GtsModelFrameData.h"
#include "RenderCommand.h"
#include "RenderResourceManager.h"

// Adapts already-extracted static draws to the existing static command/batch path.
// Called only after the current frame fence. Geometry belongs to MeshManager.
class VulkanModelStaticDraws
{
    public:
    explicit VulkanModelStaticDraws(RenderResourceManager& resources);
    void append(const GtsModelFrameData&    frame,
                uint32_t                    frameIndex,
                std::vector<RenderCommand>& commands,
                MaterialFrameData&          materials);

    private:
    struct Placement;
    RenderResourceManager&                                                                       resources;
    std::map<std::pair<const void*, uint32_t>, std::shared_ptr<Placement>>                       placements;
    std::array<std::vector<std::shared_ptr<Placement>>, GraphicsConstants::MAX_FRAMES_IN_FLIGHT> frames;
};
