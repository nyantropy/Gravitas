#pragma once

#include <vector>

#include "GtsModelFrameData.h"
#include "ParticleFrameData.h"
#include "RenderCommand.h"

// All storage belongs to the submitting frame and stays live through command recording.
struct SceneRenderInputs
{
    const std::vector<RenderCommand>&       commands;
    const MaterialFrameData&                materials;
    const std::vector<ObjectUploadCommand>& objectUploads;
    const std::vector<CameraUploadCommand>& cameraUploads;
    const ParticleFrameData&                particles;
    const GtsModelFrameData&                models;
};
