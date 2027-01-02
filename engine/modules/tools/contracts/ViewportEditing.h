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
    struct GridVertex
    {
        glm::vec3 position;
        glm::vec4 color;
    };
    struct GridTriangle
    {
        glm::uvec3                indices;
        std::optional<glm::ivec2> cell;
    };
    struct GridLine
    {
        glm::vec3 from, to;
        glm::vec4 color;
        float     width;
    };
    struct GridOverlay
    {
        std::vector<GridVertex>   vertices;
        std::vector<GridTriangle> triangles;
        std::vector<GridLine>     lines;
    };
    struct GridFeedback
    {
        bool                     changed = false;
        std::string              message;
        std::vector<std::string> branch;
    };
    struct ProceduralPart;
    struct ViewportEditing
    {
        std::vector<WorkingPlane> (*planes)(const scene::Composition&)                           = nullptr;
        std::optional<GridDescription> (*grid)(const scene::Composition&, const WorkingPlane&)   = nullptr;
        GridFeedback (*paint)(const scene::Composition&, const GridStroke&, scene::Composition*) = nullptr;
        GridOverlay (*overlay)(const scene::Composition&,
                               const WorkingPlane&,
                               const std::string& selection,
                               const GridStroke*,
                               const scene::Composition* proposal)                               = nullptr;
        std::string proceduralPrefab;
        std::vector<ProceduralPart> (*procedural)(const scene::Composition&,
                                                  const scene::Composition* previous,
                                                  const std::string&        gridKey) = nullptr;
    };
} // namespace gts::tools
