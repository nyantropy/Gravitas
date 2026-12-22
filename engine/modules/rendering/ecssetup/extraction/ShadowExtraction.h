#pragma once

#include <cstdint>
#include <span>

class ECSWorld;
struct CameraUploadCommand;
struct RenderableSnapshot;

namespace gts::rendering
{
    void extractShadowCasters(ECSWorld&                           world,
                              std::span<const RenderableSnapshot> renderables,
                              CameraUploadCommand&                camera,
                              const uint32_t                      slot);
}
