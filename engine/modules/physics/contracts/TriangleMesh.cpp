#include "TriangleMesh.h"

#include <memory>
#include <stdexcept>
#include <utility>

#include "TriangleMeshData.h"

namespace gts::physics
{
    TriangleMesh::TriangleMesh(std::vector<glm::vec3> positions, std::span<const uint32_t> indices)
        : data(std::make_shared<const TriangleMeshData>(std::move(positions), indices))
    {
    }

    TriangleMesh TriangleMesh::refitted(std::vector<glm::vec3> positions) const
    {
        if (!data || positions.size() != data->vertices.size())
            throw std::invalid_argument("Mesh refit requires one position per bound vertex");
        TriangleMesh result;
        result.data = std::make_shared<const TriangleMeshData>(std::move(positions), *data);
        return result;
    }

    std::size_t TriangleMesh::triangleCount() const
    {
        return data ? data->triangles.size() : 0;
    }
} // namespace gts::physics
