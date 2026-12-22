#pragma once
#include "GlmConfig.h"
#include <cstdint>
#include <vector>
class ECSWorld;
struct GtsStaticVertex;
namespace gts::tools
{
    struct ToolPreviewInputs;
    void installPreviewScene(ECSWorld& world, const ToolPreviewInputs& inputs);
    void appendPreviewGridLine(std::vector<GtsStaticVertex>& vertices,
                               std::vector<uint32_t>&        indices,
                               glm::vec3                     start,
                               glm::vec3                     end,
                               float                         thickness,
                               glm::vec3                     color);
} // namespace gts::tools
