#include "TriangleMeshData.h"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace gts::physics
{
    TriangleMeshData::TriangleMeshData(std::vector<glm::vec3> positions, std::span<const uint32_t> indices)
        : vertices(std::move(positions))
    {
        if (indices.empty() || indices.size() % 3 != 0)
            throw std::invalid_argument("Mesh colliders require indexed triangles");
        for (const auto& vertex : vertices)
            if (glm::any(glm::isnan(vertex)) || glm::any(glm::isinf(vertex)))
                throw std::invalid_argument("Mesh collider positions must be finite");

        triangles.reserve(indices.size() / 3);
        for (size_t i = 0; i < indices.size(); i += 3)
        {
            const glm::uvec3 face(indices[i], indices[i + 1], indices[i + 2]);
            if (std::max({face.x, face.y, face.z}) >= vertices.size())
                throw std::invalid_argument("Mesh collider index outside vertex array");
            const glm::dvec3 a(vertices[face.x]);
            const auto       area = glm::cross(glm::dvec3(vertices[face.y]) - a, glm::dvec3(vertices[face.z]) - a);
            if (glm::dot(area, area) == 0.0)
                throw std::invalid_argument("Degenerate mesh collider triangle");
            triangles.push_back(face);
        }
        nodes.emplace_back();
        partition(0, 0, triangles.size());
    }

    void TriangleMeshData::partition(size_t index, size_t first, size_t count)
    {
        auto& node       = nodes[index];
        node.minimum     = glm::vec3(std::numeric_limits<float>::max());
        node.maximum     = -node.minimum;
        const auto begin = triangles.begin() + first;
        const auto end   = begin + count;
        for (auto it = begin; it != end; ++it)
        {
            for (int i = 0; i < 3; ++i)
            {
                const auto& point = vertices[(*it)[i]];
                node.minimum      = glm::min(node.minimum, point);
                node.maximum      = glm::max(node.maximum, point);
            }
        }

        constexpr size_t leafCapacity = 6;
        if (count <= leafCapacity)
        {
            node.first = first;
            node.count = count;
            return;
        }

        // Split on the longest axis. A median split also bounds the depth for coincident centroids.
        const auto size = node.maximum - node.minimum;
        int        axis = size.x > size.y ? 0 : 1;
        if (size.z > size[axis])
            axis = 2;
        const auto centroidSum = [&](const glm::uvec3& face)
        {
            return double(vertices[face.x][axis]) + vertices[face.y][axis] + vertices[face.z][axis];
        };
        const size_t left = count / 2;
        std::ranges::nth_element(begin, begin + left, end, {}, centroidSum);
        const size_t child = nodes.size();
        node.first         = child;
        node.count         = 0;
        nodes.resize(child + 2);
        partition(child, first, left);
        partition(child + 1, first + left, count - left);
    }
} // namespace gts::physics
