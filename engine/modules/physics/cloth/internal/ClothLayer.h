#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "GlmConfig.h"
#include "TriangleMeshData.h"

namespace gts::physics
{
    struct LayerContact
    {
        glm::vec3 normal{0};
        glm::vec3 travel{0};
        float     depth = 0;
    };

    // The pattern owns the partition. Each instance refits its bounds to the current cloth tick.
    class ClothLayer
    {
        public:
        void         refit(const TriangleMeshData&    mesh,
                           std::span<const glm::vec3> points,
                           std::span<const glm::vec3> previous,
                           float                      thickness);
        LayerContact contact(const glm::vec3& point, float thickness) const;

        private:
        struct Bounds
        {
            glm::vec3 minimum;
            glm::vec3 maximum;
        };
        const TriangleMeshData* tree = nullptr;
        std::vector<Bounds>     bounds;
        std::vector<glm::vec3>  positions;
        std::vector<glm::vec3>  travel;
        std::vector<glm::vec3>  normals;
        float                   margin = 0;
    };
} // namespace gts::physics
