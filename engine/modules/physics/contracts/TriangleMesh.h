#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "GlmConfig.h"

namespace gts::physics
{
    struct TriangleMeshData;

    class TriangleMesh
    {
        public:
        // An authored mesh refers to its owning asset until the placement is bound.
        TriangleMesh() = default;
        TriangleMesh(std::vector<glm::vec3> positions, std::span<const uint32_t> indices);

        TriangleMesh refitted(std::vector<glm::vec3> positions) const;
        std::size_t  triangleCount() const;
        bool         operator==(const TriangleMesh&) const = default;

        private:
        friend struct ResolvedColliderShape;
        std::shared_ptr<const TriangleMeshData> data;
    };
} // namespace gts::physics
