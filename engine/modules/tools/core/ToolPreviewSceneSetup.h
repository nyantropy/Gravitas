#pragma once
#include "GlmConfig.h"
#include <cstdint>
#include <vector>
class ECSWorld;
class IResourceProvider;
struct GtsStaticVertex;
namespace gts::rendering
{
    struct RendererExecutionInputs;
}
namespace gts::tools
{
    void installPreviewCameraSystems(ECSWorld&                                      world,
                                     IResourceProvider&                             resources,
                                     const gts::rendering::RendererExecutionInputs& execution);
    void appendPreviewGridLine(std::vector<GtsStaticVertex>& vertices,
                               std::vector<uint32_t>&        indices,
                               glm::vec3                     start,
                               glm::vec3                     end,
                               float                         thickness,
                               glm::vec3                     color);
} // namespace gts::tools
