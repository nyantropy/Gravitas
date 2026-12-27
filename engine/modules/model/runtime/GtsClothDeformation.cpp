#include "GtsClothDeformation.h"

#include <memory>
#include <span>
#include <stdexcept>
#include <utility>

#include "GtsModelInstance.h"
#include "GtsModelValidationMath.h"
#include "GtsRealizedModel.h"
#include "GtsSkinPalette.h"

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
        const auto& p        = particle.position;
        glm::vec3   target(0);
        for (int j = 0; j < 4; ++j)
        {
            const float weight = particle.weights[j];
            if (weight <= 0)
                continue;

            // Skin the affine position directly. Cloth never uses the homogeneous component.
            const auto& joint  = matrices[particle.joints[j]];
            const auto& x      = joint[0];
            const auto& y      = joint[1];
            const auto& z      = joint[2];
            const auto& origin = joint[3];
            target.x += weight * ((x.x * p.x + y.x * p.y) + (z.x * p.z + origin.x));
            target.y += weight * ((x.y * p.x + y.y * p.y) + (z.y * p.z + origin.y));
            target.z += weight * ((x.z * p.x + y.z * p.y) + (z.z * p.z + origin.z));
        }
        positions[i] = target;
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

    auto surface = std::make_shared<GtsClothDeformation>();
    surface->particles.reserve(positions.size());
    auto& bounds = surface->bounds;
    bounds.min = bounds.max = positions.front();
    bool moved = false;
    for (size_t i = 0; i < targets.size(); ++i)
    {
        if (!hasFiniteComponents(targets[i]) || !hasFiniteComponents(positions[i]))
            throw std::invalid_argument("Non-finite cloth surface position");
        const bool displaced = targets[i] != positions[i];
        moved |= displaced;
        surface->particles.emplace_back(positions[i], displaced ? 1.f : 0.f);
        bounds.min = glm::min(bounds.min, positions[i]);
        bounds.max = glm::max(bounds.max, positions[i]);
    }
    if (!moved)
    {
        clearClothSurface(garment);
        return;
    }

    // Each binding lies within the particle box enlarged by its rotated offset.
    const auto& info = realized->cloth.at(garment);
    bounds.min -= glm::vec3(info.maxOffset);
    bounds.max += glm::vec3(info.maxOffset);
    bounds.valid           = true;
    surface->garment       = std::shared_ptr<const GtsModelCloth>(resource, &garments[garment]);
    surface->firstParticle = info.firstParticle;
    clothSurfaces[garment] = std::move(surface);
}
