#pragma once

#include <optional>
#include "Entity.h"
#include "GlmConfig.h"
#include "RendererExecutionInputs.h"
class ECSWorld;
class IResourceProvider;

namespace gts::rendering
{

    void installRendererCameraSceneFeature(ECSWorld&                      world,
                                           IResourceProvider*             resources,
                                           const RendererExecutionInputs& execution);

    // Apply camera edits made after the scene camera pass. INVALID_ENTITY restores scene selection.
    // Selection now applies in the scene camera pass.
    void selectCamera(ECSWorld& world, Entity preferredCamera);

    std::optional<glm::mat4> cameraViewProjection(const ECSWorld& world, Entity camera);
} // namespace gts::rendering
