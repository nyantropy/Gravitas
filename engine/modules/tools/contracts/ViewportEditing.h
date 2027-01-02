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
    enum class GridGesture
    {
        Stroke,
        Rectangle,
        Segment
    };
    struct GridOperation
    {
        std::string key, label;
        GridGesture gesture = GridGesture::Stroke;
        std::string parameter;
        int         minimum = 0, maximum = 0, initial = 0;
    };
    struct GridDescription
    {
        std::string                key;
        glm::vec2                  origin{}, spacing{1};
        glm::ivec2                 size{};
        std::vector<GridOperation> operations;
    };
    struct GridStroke
    {
        std::string             grid, operation;
        int                     value = 0;
        glm::ivec2              start{}, end{};
        std::vector<glm::ivec2> cells;
    };
    struct GridLine
    {
        glm::vec3 from, to;
        bool      warning = false;
    };
    struct GridFeedback
    {
        bool                  changed = false;
        std::string           message;
        std::vector<GridLine> lines;
    };
    struct ViewportEditing
    {
        std::vector<WorkingPlane> (*planes)(const scene::Composition&)                           = nullptr;
        std::optional<GridDescription> (*grid)(const scene::Composition&, const WorkingPlane&)   = nullptr;
        GridFeedback (*paint)(const scene::Composition&, const GridStroke&, scene::Composition*) = nullptr;
    };
} // namespace gts::tools
