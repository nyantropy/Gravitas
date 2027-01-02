#pragma once
#include "GtsStaticVertex.h"
#include "Entity.h"
#include <vector>
#include <string>
#include <cstdint>

namespace gts::tools
{
    struct ToolProceduralPartComponent
    {
        Entity      anchor;
        std::string key;
    };
    struct ProceduralPart
    {
        std::string                  key;
        std::vector<GtsStaticVertex> vertices;
        std::vector<uint32_t>        indices;
        std::string                  texturePath;
        glm::vec4                    tint{1};
    };
} // namespace gts::tools
