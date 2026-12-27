#include "GtsClothDeformation.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include <gtc/quaternion.hpp>

#include "GtsModelInstance.h"
#include "GtsModelValidationMath.h"
#include "GtsRealizedModel.h"
#include "GtsSkinPalette.h"

namespace
{
    glm::mat4 skinTransform(std::span<const glm::mat4> matrices, const glm::uvec4& joints, const glm::vec4& weights)
    {
        glm::mat4 skin(0);
        for (int j = 0; j < 4; ++j)
            skin += weights[j] * matrices[joints[j]];
        return skin;
    }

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

void GtsModelInstance::sampleClothTargets(uint32_t garment, std::span<glm::vec3> positions) const
{
    const auto garments = clothGarments();
    if (garment >= garments.size() || positions.size() != garments[garment].particles.size())
        throw std::invalid_argument("Cloth target sampling requires a garment and one position per particle");

    const auto& cloth    = garments[garment];
    const auto& matrices = palette(cloth.skinBinding)->matrices;
    for (size_t i = 0; i < positions.size(); ++i)
    {
        const auto& particle = cloth.particles[i];
        const auto  skin     = skinTransform(matrices, particle.joints, particle.weights);
        positions[i]         = glm::vec3(skin * glm::vec4(particle.position, 1));
    }
}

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

    const auto& cloth = garments[garment];
    const auto  occurrence =
        std::ranges::find(realized->occurrences, cloth.garmentNode, &GtsRealizedModelOccurrence::modelNodeIndex);
    if (occurrence == realized->occurrences.end())
        throw std::invalid_argument("Cloth needs a realized garment");
    const auto&            vertices = realized->geometry[occurrence->geometryIndex].skinnedMesh()->vertices;
    const auto&            matrices = palette(cloth.skinBinding)->matrices;
    std::vector<glm::mat3> rotations(cloth.triangles.size(), glm::mat3(1));
    for (size_t i = 0; i < cloth.triangles.size(); ++i)
    {
        const auto& t         = cloth.triangles[i];
        const auto  displaced = surfaceFrame(positions[t.x], positions[t.y], positions[t.z]);
        const auto  rest =
            surfaceFrame(cloth.particles[t.x].position, cloth.particles[t.y].position, cloth.particles[t.z].position);
        // A collapsed face has no reliable orientation. Its barycentric translation still applies.
        if (displaced && rest)
            rotations[i] = *displaced * glm::transpose(*rest);
    }

    auto surface = std::make_shared<GtsClothDeformation>();
    surface->vertices.resize(cloth.bindings.size());
    for (size_t i = 0; i < cloth.bindings.size(); ++i)
    {
        const auto& binding = cloth.bindings[i];
        if (binding.influence == 0)
            continue;

        const auto& triangle = cloth.triangles[binding.triangle];
        if (positions[triangle.x] == targets[triangle.x] && positions[triangle.y] == targets[triangle.y] &&
            positions[triangle.z] == targets[triangle.z])
            continue;

        // Only transfer the difference. Morphing and skinning already supply the animated garment.
        // The visible skin can follow different bones from the proxy, especially across a bent joint.
        const auto& source   = vertices[i];
        const auto  skin     = skinTransform(matrices, source.joints, source.weights);
        const auto& frame    = rotations[binding.triangle];
        auto        position = frame * binding.offset;
        for (int j = 0; j < 3; ++j)
            position += binding.barycentric[j] * positions[triangle[j]];
        auto& vertex        = surface->vertices[i];
        const auto displacement         = binding.influence * (position - glm::vec3(skin * glm::vec4(source.pos, 1)));
        vertex.displacementAndInfluence = {displacement, binding.influence};
        // Blending joint matrices can introduce scale and shear. Extract a rotation before converting to a quaternion.
        const auto skinFrame  = surfaceFrame(glm::vec3(0), glm::vec3(skin[0]), glm::vec3(skin[1]));
        const auto correction = skinFrame ? glm::quat_cast(frame * glm::transpose(*skinFrame)) : glm::quat(1, 0, 0, 0);
        const auto rotation =
            binding.influence == 1 ? correction : glm::slerp(glm::quat(1, 0, 0, 0), correction, binding.influence);
        vertex.rotation       = {rotation.x, rotation.y, rotation.z, rotation.w};
        if (!hasFiniteComponents(displacement) || !hasFiniteComponents(vertex.rotation))
            throw std::invalid_argument("Non-finite garment deformation");
        surface->maxDisplacement = glm::max(surface->maxDisplacement, glm::abs(displacement));
    }
    clothSurfaces[garment] = std::move(surface);
}
