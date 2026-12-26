#include "TriangleMesh.h"

#include <memory>
#include <utility>

#include "TriangleMeshData.h"

namespace gts::physics
{
    TriangleMesh::TriangleMesh(std::vector<glm::vec3> positions, std::span<const uint32_t> indices)
        : data(std::make_shared<const TriangleMeshData>(std::move(positions), indices))
    {
    }

    std::size_t TriangleMesh::triangleCount() const
    {
        return data ? data->triangles.size() : 0;
    }
} // namespace gts::physics
