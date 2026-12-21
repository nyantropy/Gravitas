#pragma once

#include <cstdint>
#include <span>

#include "GtsRenderStage.h"

class RenderResourceManager;
struct CameraUploadCommand;

// Forward shading reads the prepared lights from the same uniform block as the view.
class LightingPreparationStage final : public GtsRenderStage
{
    public:
    explicit LightingPreparationStage(RenderResourceManager& resources);
    void declareResources(GtsFrameGraph& graph) override;
    void record(VkCommandBuffer cmd, GtsFrameGraph& graph, uint32_t imageIndex, uint32_t currentFrame) override;

    private:
    void uploadLitViews(std::span<const CameraUploadCommand> views, uint32_t frameIndex, bool mainView) const;

    RenderResourceManager& resources;
};
