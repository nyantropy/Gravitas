#include "ClothComponent.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "ClothPattern.h"
#include "ECSWorld.h"
#include "GtsAnimationPose.h"
#include "GtsModelInstance.h"
#include "ModelInstanceComponent.h"
#include "WorldTransformComponent.h"

namespace gts::physics
{
    namespace
    {
        constexpr double StepSeconds = 1.0 / 120.0;
        constexpr int    MaxSteps    = 8;
        constexpr int    Iterations  = 5;
    } // namespace

    ClothComponent::ClothComponent(std::shared_ptr<const ClothPattern> definition) : pattern(std::move(definition))
    {
        if (!pattern)
            throw std::invalid_argument("Cloth needs a prepared pattern");
        for (const auto& garment : pattern->garments)
            states.emplace_back().settings = garment.settings;
    }

    std::span<ClothGarment> ClothComponent::garments()
    {
        return states;
    }

    std::span<const ClothGarment> ClothComponent::garments() const
    {
        return states;
    }

    std::span<const ClothDistance> ClothComponent::edges(uint32_t garment) const
    {
        return pattern->garments.at(garment).stretch;
    }

    std::span<const glm::vec3> ClothGarment::positions() const
    {
        return points;
    }

    void ClothGarment::step(const GarmentPattern& garment,
                            const GtsModelCloth&  surface,
                            const glm::vec3&      gravity,
                            const glm::vec3&      up)
    {
        constexpr float dt              = static_cast<float>(StepSeconds);
        constexpr float complianceScale = 1e-6f / (dt * dt);
        const float     damping         = std::exp(-settings.damping * dt);
        const auto&     particles       = surface.particles;
        previous                        = points;
        for (size_t i = 0; i < points.size(); ++i)
            if (particles[i].pin < 1)
                points[i] += dt * (damping * velocity[i] + gravity * dt);

        // XPBD multipliers persist across iterations of one fixed step.
        distanceLambda.assign(garment.stretch.size() + garment.bend.size(), 0.0f);
        anchorLambda.assign(points.size(), glm::vec3(0));
        for (int iteration = 0; iteration < Iterations; ++iteration)
        {
            size_t     constraint     = 0;
            const auto solveDistances = [&](const std::vector<ClothDistance>& distances, float compliance)
            {
                const float alpha = compliance * complianceScale;
                for (const auto& [a, b, rest] : distances)
                {
                    auto&      lambda = distanceLambda[constraint++];
                    const bool freeA  = particles[a].pin < 1;
                    const bool freeB  = particles[b].pin < 1;
                    if (!freeA && !freeB)
                        continue;
                    const auto  delta  = points[a] - points[b];
                    const float length = glm::length(delta);
                    if (length < 1e-8f)
                        continue;
                    const float change = (rest - length - alpha * lambda) / (freeA + freeB + alpha);
                    lambda += change;
                    const auto correction = delta * (change / length);
                    if (freeA)
                        points[a] += correction;
                    if (freeB)
                        points[b] -= correction;
                }
            };
            solveDistances(garment.stretch, settings.stretch);
            solveDistances(garment.bend, settings.bend);

            for (size_t i = 0; i < points.size(); ++i)
            {
                const float pin = particles[i].pin;
                if (pin == 1)
                    continue;
                auto& point = points[i];
                if (pin > 0)
                {
                    // Multiply both sides by pin to avoid dividing by a near-zero weight.
                    const float alpha  = settings.attachment * complianceScale * (1 - pin);
                    const auto  change = (pin * (targets[i] - point) - alpha * anchorLambda[i]) / (pin + alpha);
                    anchorLambda[i] += change;
                    point += change;
                }

                for (size_t j = 0; j < centers.size(); ++j)
                {
                    const auto  delta  = point - centers[j];
                    const float square = glm::dot(delta, delta);
                    const float radius = garment.spheres[j].radius;
                    if (square < radius * radius)
                        point = centers[j] + radius * (square > 1e-16f ? delta / std::sqrt(square) : up);
                }
                // The character origin marks the walkable surface.
                point -= up * std::min(0.0f, glm::dot(up, point));
            }
        }
        for (size_t i = 0; i < points.size(); ++i)
            velocity[i] = (points[i] - previous[i]) / dt;
    }

    void ClothComponent::advance(GtsModelInstance& instance, const glm::mat4& placement, double seconds)
    {
        if (instance.model() != pattern->model || !std::isfinite(seconds) || seconds < 0)
            throw std::invalid_argument("Cloth needs its original model and finite nonnegative elapsed time");
        const glm::mat3 basis(placement);
        if (!(std::abs(glm::determinant(basis)) > 1e-12f))
            throw std::invalid_argument("Cloth requires invertible model placement");
        const glm::vec3 worldUp(0, 1, 0);
        const auto      up       = glm::normalize(glm::transpose(basis) * worldUp);
        const auto      down     = glm::inverse(basis) * -worldUp;
        const auto      surfaces = instance.clothGarments();
        for (uint32_t index = 0; index < states.size(); ++index)
        {
            auto& state = states[index];
            if (state.reset || !state.settings.enabled)
            {
                if (!state.points.empty())
                    instance.clearClothSurface(index);
                state.points.clear();
                state.remainder        = 0;
                state.stepMilliseconds = 0;
                state.reset            = false;
                if (!state.settings.enabled)
                    continue;
            }

            const auto& garment = pattern->garments[index];
            const auto& surface = surfaces[index];
            state.targets.resize(surface.particles.size());
            instance.sampleClothTargets(index, state.targets);
            if (state.points.empty())
            {
                state.points = state.targets;
                state.velocity.assign(state.points.size(), glm::vec3(0));
            }
            // Pinned particles follow the evaluated pose even between fixed steps.
            for (size_t i = 0; i < state.points.size(); ++i)
                if (surface.particles[i].pin == 1)
                    state.points[i] = state.targets[i];
            state.remainder += std::min(seconds, MaxSteps * StepSeconds);
            if (state.remainder >= StepSeconds)
            {
                const auto& pose = instance.animationOccurrences()[garment.hierarchyUse].pose();
                state.centers.resize(garment.spheres.size());
                for (size_t i = 0; i < garment.spheres.size(); ++i)
                {
                    const auto& sphere = garment.spheres[i];
                    state.centers[i]   = glm::vec3(pose.modelTransforms[sphere.node] * glm::vec4(sphere.center, 1));
                }
                const auto start = std::chrono::steady_clock::now();
                int        steps = 0;
                while (state.remainder >= StepSeconds)
                {
                    state.step(garment, surface, down * state.settings.gravity, up);
                    state.remainder -= StepSeconds;
                    ++steps;
                }
                const auto  elapsed = std::chrono::steady_clock::now() - start;
                const float cost    = std::chrono::duration<float, std::milli>(elapsed).count() / steps;
                state.stepMilliseconds =
                    state.stepMilliseconds == 0 ? cost : std::lerp(state.stepMilliseconds, cost, 0.05f);
            }
            instance.setClothSurface(index, state.targets, state.points);
        }
    }

    void advanceCloth(ECSWorld& world, double seconds)
    {
        world.forEach<ClothComponent, ModelInstanceComponent, WorldTransformComponent>(
            [&](Entity,
                ClothComponent&                cloth,
                const ModelInstanceComponent&  model,
                const WorldTransformComponent& transform)
            {
                if (!model.instance)
                    throw std::invalid_argument("Cloth needs a model instance");
                cloth.advance(*model.instance, transform.matrix, seconds);
            });
    }
} // namespace gts::physics
