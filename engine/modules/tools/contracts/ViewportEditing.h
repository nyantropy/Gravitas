#pragma once
#include <vector>
#include <string>
#include <optional>
#include "GlmConfig.h"
namespace gts::scene
{
    struct Composition;
}
namespace gts::tools
{
    struct WorkingPlane
    {
        std::string              key, label;
        glm::vec3                origin{};
        glm::vec3                u{1, 0, 0}, v{0, 0, 1};
        glm::vec2                halfExtent{5, 5};
        std::optional<glm::vec2> heightRange;
    };
    struct ViewportEditing
    {
        std::vector<WorkingPlane> (*planes)(const scene::Composition&) = nullptr;
    };
} // namespace gts::tools
