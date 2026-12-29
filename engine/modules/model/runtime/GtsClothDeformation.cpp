#include "GtsClothDeformation.h"

#include <algorithm>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>

#include "GtsModelInstance.h"
#include "GtsModelValidationMath.h"
#include "GtsRealizedModel.h"
#include "GtsSkinPalette.h"

bool GtsModelInstance::garmentVisible(uint32_t garment) const
{
    if (garment >= clothSurfaces.size())
        throw std::out_of_range("Unknown garment");
    if (partStyles.empty())
        return true;
    const auto occurrence = std::ranges::find(realized->occurrences, garment, &GtsRealizedModelOccurrence::garmentIndex);
    if (occurrence == realized->occurrences.end())
        throw std::logic_error("Garment has no renderable occurrence");
    const auto count = realized->geometry[occurrence->geometryIndex].primitives().size();
    return std::ranges::any_of(std::span(partStyles).subspan(occurrence->firstPart, count),
                               &gts::assets::PartStyle::visible);
}

void GtsModelInstance::sampleClothTargets(uint32_t garment, std::span<glm::vec3> positions) const
{
    const auto garments = clothGarments();
    if (garment >= garments.size() || positions.size() != garments[garment].particles.size())
        throw std::invalid_argument("Cloth target sampling requires a garment and one position per particle");

    const auto& cloth    = garments[garment];
    const auto* matrices = palette(cloth.skinBinding)->matrices.data();
    auto*       output   = positions.data();
    for (const auto& particle : cloth.particles)
    {
        const auto& p = particle.position;
        glm::vec3   target(0);
        const auto  addInfluence = [&](uint32_t index, float weight)
        {
            if (weight <= 0)
                return;

            // Skin the affine position directly. Cloth never uses the homogeneous component.
            const auto& joint  = matrices[index];
            const auto& x      = joint[0];
            const auto& y      = joint[1];
            const auto& z      = joint[2];
            const auto& origin = joint[3];
            target.x += weight * ((x.x * p.x + y.x * p.y) + (z.x * p.z + origin.x));
            target.y += weight * ((x.y * p.x + y.y * p.y) + (z.y * p.z + origin.y));
            target.z += weight * ((x.z * p.x + y.z * p.y) + (z.z * p.z + origin.z));
        };
        addInfluence(particle.joints.x, particle.weights.x);
        addInfluence(particle.joints.y, particle.weights.y);
        addInfluence(particle.joints.z, particle.weights.z);
        addInfluence(particle.joints.w, particle.weights.w);
        *output++ = target;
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
    surface->particles.resize(positions.size());
    auto* particles = surface->particles.data();
    auto& bounds    = surface->bounds;
    bounds.min = bounds.max = positions.front();
    bool        moved       = false;
    const auto  count       = targets.size();
    const auto* animated    = targets.data();
    const auto* solved      = positions.data();
    for (size_t i = 0; i < count; ++i)
    {
        const auto& position = solved[i];
        const auto& target   = animated[i];
        if (!hasFiniteComponents(target) || !hasFiniteComponents(position))
            throw std::invalid_argument("Non-finite cloth surface position");
        const bool displaced = target != position;
        moved |= displaced;
        particles[i] = {position, displaced ? 1.f : 0.f};
        bounds.min.x = std::min(bounds.min.x, position.x);
        bounds.min.y = std::min(bounds.min.y, position.y);
        bounds.min.z = std::min(bounds.min.z, position.z);
        bounds.max.x = std::max(bounds.max.x, position.x);
        bounds.max.y = std::max(bounds.max.y, position.y);
        bounds.max.z = std::max(bounds.max.z, position.z);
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
