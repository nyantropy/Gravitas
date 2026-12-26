#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "GlmConfig.h"

namespace gts::physics
{
    struct TriangleMeshData
    {
        struct Node
        {
            glm::vec3 minimum;
            glm::vec3 maximum;
            // A leaf indexes contiguous triangles. A branch indexes two adjacent children.
            size_t first;
            size_t count;
        };

        TriangleMeshData(std::vector<glm::vec3> positions, std::span<const uint32_t> indices);

        std::vector<glm::vec3>  vertices;
        std::vector<glm::uvec3> triangles;
        std::vector<Node>       nodes;

        private:
        void partition(size_t index, size_t first, size_t count);
    };
} // namespace gts::physics
