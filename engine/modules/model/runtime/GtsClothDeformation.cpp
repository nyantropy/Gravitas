#include "GtsClothDeformation.h"

#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include <gtc/quaternion.hpp>

#include "GtsModelInstance.h"
#include "GtsModelValidationMath.h"

namespace
{
    struct TriangleMotion
    {
        glm::mat3 offsetChange{0};
        glm::quat rotation{1, 0, 0, 0};
    };

    std::optional<glm::mat3> surfaceFrame(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c)
    {
        const auto edge   = b - a;
        const auto side   = c - a;
        const auto normal = glm::cross(edge, side);
        if (!(glm::dot(normal, normal) > 1e-10f * glm::dot(edge, edge) * glm::dot(side, side)))
            return std::nullopt;
        const auto x = glm::normalize(edge);
        const auto z = glm::normalize(normal);
        return glm::mat3(x, glm::cross(z, x), z);
    }
} // namespace

void GtsModelInstance::clearClothSurface(uint32_t garment)
{
    clothSurfaces.at(garment).reset();
}

void GtsModelInstance::setClothSurface(uint32_t                   garment,
                                       std::span<const glm::vec3> targets,
                                       std::span<const glm::vec3> positions)
{
    using gts::model::validation_detail::hasFiniteComponents;
    const auto garments = clothGarments();
    if (garment >= garments.size() || targets.size() != garments[garment].particles.size() ||
        positions.size() != targets.size())
        throw std::invalid_argument("Cloth needs one target and one position per garment particle");

    bool moved = false;
    for (size_t i = 0; i < targets.size(); ++i)
    {
        if (!hasFiniteComponents(targets[i]) || !hasFiniteComponents(positions[i]))
            throw std::invalid_argument("Non-finite cloth surface position");
        moved = moved || targets[i] != positions[i];
    }
    if (!moved)
    {
        clearClothSurface(garment);
        return;
    }

    const auto&                 cloth = garments[garment];
    std::vector<TriangleMotion> motions(cloth.triangles.size());
    for (size_t i = 0; i < cloth.triangles.size(); ++i)
    {
        const auto& t         = cloth.triangles[i];
        const auto  animated  = surfaceFrame(targets[t.x], targets[t.y], targets[t.z]);
        const auto  displaced = surfaceFrame(positions[t.x], positions[t.y], positions[t.z]);
        const auto  rest =
            surfaceFrame(cloth.particles[t.x].position, cloth.particles[t.y].position, cloth.particles[t.z].position);
        // A collapsed face has no reliable orientation. Its barycentric translation still applies.
        if (!animated || !displaced || !rest)
            continue;
        motions[i].offsetChange = (*displaced - *animated) * glm::transpose(*rest);
        motions[i].rotation     = glm::normalize(glm::quat_cast(*displaced * glm::transpose(*animated)));
    }

    auto surface = std::make_shared<GtsClothDeformation>();
    surface->vertices.resize(cloth.bindings.size());
    for (size_t i = 0; i < cloth.bindings.size(); ++i)
    {
        const auto& binding = cloth.bindings[i];
        if (binding.influence == 0)
            continue;

        // Only transfer the difference. Morphing and skinning already supply the animated garment.
        const auto& triangle = cloth.triangles[binding.triangle];
        const auto& motion   = motions[binding.triangle];
        auto        delta    = motion.offsetChange * binding.offset;
        for (int j = 0; j < 3; ++j)
        {
            const auto point = triangle[j];
            delta += binding.barycentric[j] * (positions[point] - targets[point]);
        }
        auto& vertex        = surface->vertices[i];
        vertex.displacement = binding.influence * delta;
        const auto rotation = glm::slerp(glm::quat(1, 0, 0, 0), motion.rotation, binding.influence);
        vertex.rotation     = {rotation.x, rotation.y, rotation.z, rotation.w};
        if (!hasFiniteComponents(vertex.displacement) || !hasFiniteComponents(vertex.rotation))
            throw std::invalid_argument("Non-finite garment deformation");
        surface->maxDisplacement = glm::max(surface->maxDisplacement, glm::abs(vertex.displacement));
    }
    clothSurfaces[garment] = std::move(surface);
}
