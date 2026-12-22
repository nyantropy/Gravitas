#pragma once

#include <cstdint>
#include <vector>

#include "GtsModelFrameData.h"
#include "ParticleFrameData.h"
#include "RenderCommand.h"
#include "RenderViewport.h"
#include "ResourceTypes.h"

struct EditorPreviewRenderData
{
    bool                             enabled        = false;
    uint32_t                         width          = 1;
    uint32_t                         height         = 1;
    texture_id_type                  colorTextureID = 0;
    RenderViewportRect               viewport       = RenderViewportRect::full(1, 1);
    std::vector<RenderCommand>       renderList;
    MaterialFrameData                materialFrameData;
    std::vector<ObjectUploadCommand> objectUploads;
    std::vector<CameraUploadCommand> cameraUploads;
    GtsModelFrameData                modelFrame;
    ParticleFrameData                particleData;

    bool valid() const;
};

struct EditorPreviewRenderComponent
{
    EditorPreviewRenderData data;
};
