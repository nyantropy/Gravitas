#include "ClothComponent.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <exception>
#include <optional>
#include <stdexcept>
#include <utility>

#include "ClothPattern.h"
#include "ClothLayer.h"
#include "ECSWorld.h"
#include "GtsAnimationPose.h"
#include "GtsModelInstance.h"
#include "ModelInstanceComponent.h"
#include "WorldTransformComponent.h"
#include "threading/ThreadPool.h"

namespace gts::physics
{
    namespace
    {
        constexpr double StepSeconds      = 1.0 / 60.0;
        constexpr int    MaxSteps         = 2;
        constexpr int    Iterations       = 2;
        constexpr float  TeleportDistance = 0.5f;
        constexpr double MaxFrameSeconds  = 0.25;
    } // namespace

    ClothComponent::ClothComponent(std::shared_ptr<const ClothPattern> definition) : pattern(std::move(definition))
    {
        if (!pattern)
            throw std::invalid_argument("Cloth needs a prepared pattern");
        for (const auto& garment : pattern->garments)
            states.emplace_back().settings = garment.settings;
        layers.resize(states.size());
    }

    ClothComponent::~ClothComponent()                                    = default;
    ClothComponent::ClothComponent(const ClothComponent&)                = default;
    ClothComponent::ClothComponent(ClothComponent&&) noexcept            = default;
    ClothComponent& ClothComponent::operator=(const ClothComponent&)     = default;
    ClothComponent& ClothComponent::operator=(ClothComponent&&) noexcept = default;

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
        return displayed;
    }

    void ClothGarment::sampleContacts(const GarmentPattern& garment, float fraction)
    {
        capsules.resize(garment.contacts.size());
        for (size_t i = 0; i < capsules.size(); ++i)
        {
            const auto& a             = lastPose.segments[i];
            const auto& b             = pose.segments[i];
            const auto  start         = glm::mix(a.start, b.start, fraction);
            const auto  end           = glm::mix(a.end, b.end, fraction);
            const auto  axis          = end - start;
            const float radius        = garment.contacts[i].radius + settings.thicknessMm * 0.001f;
            const float lengthSquared = glm::dot(axis, axis);
            // Spheres use the same projection with coincident endpoints.
            capsules[i] = {start,
                           axis,
                           lengthSquared > 1e-16f ? 1.0f / lengthSquared : 0.0f,
                           radius,
                           glm::min(start, end) - radius,
                           glm::max(start, end) + radius};
        }
    }

    void ClothGarment::projectContacts(
        glm::vec3& point, const glm::vec3& up, float floor, std::span<const ClothLayer> layers, glm::vec3* prior) const
    {
        float      deepest = 0;
        glm::vec3  contactNormal(0);
        glm::vec3  contactTravel(0);
        const auto resolve = [&](const glm::vec3& normal, float depth, const glm::vec3& travel)
        {
            point += depth * normal;
            if (depth <= deepest)
                return;
            deepest       = depth;
            contactNormal = normal;
            contactTravel = travel;
        };

        // A leg can push a particle back into the hip or floor. Revisit only points that moved.
        constexpr int MaxContactPasses = 8;
        const auto    count            = capsules.size();
        const auto*   contacts         = capsules.data();
        const float   thickness        = settings.thicknessMm * 0.001f;
        for (int pass = 0; pass < MaxContactPasses; ++pass)
        {
            const auto start = point;
            for (size_t i = 0; i < count; ++i)
            {
                const auto& capsule = contacts[i];
                if (point.y < capsule.minimum.y || point.y > capsule.maximum.y || point.x < capsule.minimum.x ||
                    point.x > capsule.maximum.x || point.z < capsule.minimum.z || point.z > capsule.maximum.z)
                    continue;
                const auto  offset = point - capsule.start;
                const float t = std::clamp(glm::dot(offset, capsule.axis) * capsule.inverseLengthSquared, 0.0f, 1.0f);
                const auto  delta  = offset - t * capsule.axis;
                const float square = glm::dot(delta, delta);
                if (square >= capsule.radius * capsule.radius)
                    continue;
                const float distance = std::sqrt(square);
                auto        normal   = up;
                if (distance > 1e-8f)
                    normal = delta / distance;
                else if (capsule.inverseLengthSquared > 0)
                {
                    // On the centerline, pushing along the capsule could leave the point inside.
                    const auto& axis = capsule.axis;
                    const auto  side = std::abs(axis.x) < std::abs(axis.y) ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
                    normal           = glm::normalize(glm::cross(axis, side));
                }
                glm::vec3 travel(0);
                if (prior)
                {
                    const auto& last = anchors.segments[i];
                    travel           = capsule.start + t * capsule.axis - glm::mix(last.start, last.end, t);
                }
                resolve(normal, capsule.radius - distance, travel);
            }
            for (size_t i = 0; i < layers.size(); ++i)
            {
                const auto hit = layers[i].contact(point, thickness);
                if (hit.depth > 0)
                    resolve(hit.normal, hit.depth, hit.travel);
            }
            // The character origin marks the walkable surface.
            const float depth = floor + thickness - glm::dot(up, point);
            if (depth > 0)
                resolve(up, depth, glm::vec3(0));
            if (deepest == 0)
                return;
            const auto correction = point - start;
            if (glm::dot(correction, correction) < 1e-10f)
                break;
        }
        if (!prior)
            return;

        // Adjust the next velocity without pulling the separated particle into a neighbouring collider.
        const auto  motion   = point - *prior - contactTravel;
        const float outward  = glm::dot(motion, contactNormal);
        const auto  slip     = motion - outward * contactNormal;
        *prior += limitedSlip(slip, settings.friction * deepest);

        // Recover from embedded poses without turning the push out into a launch velocity.
        *prior += contactNormal * std::max(0.0f, outward);
    }

    void ClothGarment::step(const GarmentPattern&       garment,
                            const GtsModelCloth&        surface,
                            const glm::vec3&            gravity,
                            const glm::vec3&            up,
                            float                       floor,
                            std::span<const ClothLayer> layers,
                            ClothLayer&                 self)
    {
        constexpr float dt              = static_cast<float>(StepSeconds);
        constexpr float complianceScale = 1e-6f / (dt * dt);
        const float     damping         = std::exp(-settings.damping * dt);
        const auto&     particles       = surface.particles;
        previous                        = points;
        // Freeze contact directions on the last solved pose before predicting motion.
        self.findFolds(garment, surface, previous, settings.thicknessMm * 0.001f);
        for (size_t i = 0; i < points.size(); ++i)
            if (particles[i].pin == 1)
                points[i] = anchors.targets[i];
            else
                points[i] += dt * (damping * velocity[i] + gravity * dt);

        // XPBD multipliers persist across iterations of one fixed step.
        distanceLambda.assign(garment.stretch.size() + garment.bend.size(), 0.0f);
        anchorLambda.assign(points.size(), glm::vec3(0));
        for (int iteration = 0; iteration < Iterations; ++iteration)
        {
            auto*       multipliers    = distanceLambda.data();
            size_t      constraint     = 0;
            const auto* vertices       = particles.data();
            auto*       positions      = points.data();
            const auto  solveDistances = [&](const std::vector<ClothDistance>& distances, float compliance)
            {
                const float alpha = compliance * complianceScale;
                for (const auto& [a, b, rest] : distances)
                {
                    auto&      lambda = multipliers[constraint++];
                    const bool freeA  = vertices[a].pin < 1;
                    const bool freeB  = vertices[b].pin < 1;
                    if (!freeA && !freeB)
                        continue;
                    auto&       first  = positions[a];
                    auto&       second = positions[b];
                    const float dx     = first.x - second.x;
                    const float dy     = first.y - second.y;
                    const float dz     = first.z - second.z;
                    const float length = std::sqrt(dx * dx + dy * dy + dz * dz);
                    if (length < 1e-8f)
                        continue;
                    const float change = (rest - length - alpha * lambda) / (freeA + freeB + alpha);
                    lambda += change;
                    const float scale   = change / length;
                    const auto  correct = [&](glm::vec3& point, float factor)
                    {
                        point.x += dx * factor;
                        point.y += dy * factor;
                        point.z += dz * factor;
                    };
                    if (freeA)
                        correct(first, scale);
                    if (freeB)
                        correct(second, -scale);
                }
            };
            solveDistances(garment.stretch, settings.stretch);
            solveDistances(garment.bend, settings.bend);

            for (size_t i = 0; i < points.size(); ++i)
            {
                const float pin = particles[i].pin;
                if (pin > 0 && pin < 1)
                {
                    auto& point = points[i];
                    // Multiply both sides by pin to avoid dividing by a near-zero weight.
                    const float alpha  = settings.attachment * complianceScale * (1 - pin);
                    const auto  change = (pin * (anchors.targets[i] - point) - alpha * anchorLambda[i]) / (pin + alpha);
                    anchorLambda[i] += change;
                    point += change;
                }
            }

            // A fold pressed against a collider needs both constraints to converge.
            if (iteration == Iterations - 1)
            {
                constexpr int MaxFoldPasses = 5;
                for (int pass = 0; pass < MaxFoldPasses; ++pass)
                {
                    const auto moved = self.separateFolds(points, settings.friction);
                    if (moved.empty())
                        break;
                    for (const auto i : moved)
                        projectContacts(points[i], up, floor, layers);
                }
            }
            self.separateFolds(points, settings.friction);
            for (size_t i = 0; i < points.size(); ++i)
            {
                if (particles[i].pin == 1)
                    continue;
                auto& point = points[i];
                // Let stretch and bend redistribute a layer correction, then restore clearance at the end.
                if (iteration == Iterations - 1)
                {
                    auto prior = previous[i];
                    projectContacts(point, up, floor, layers, &prior);
                    freeMotion[i] += point - previous[i];
                    velocity[i] = (point - prior) / dt;
                }
                else
                    projectContacts(point, up, floor, layers);
            }
        }
        for (size_t i = 0; i < capsules.size(); ++i)
            anchors.segments[i] = {capsules[i].start, capsules[i].start + capsules[i].axis};
    }

    struct ClothComponent::Frame
    {
        std::span<const GtsModelCloth> surfaces;
        glm::vec3                      up;
        glm::vec3                      down;
        glm::vec3                      origin;
        double                         elapsed;
    };

    ClothComponent::Frame ClothComponent::sample(GtsModelInstance& instance, const glm::mat4& placement, double seconds)
    {
        if (instance.model() != pattern->model || !std::isfinite(seconds) || seconds < 0)
            throw std::invalid_argument("Cloth needs its original model and finite nonnegative elapsed time");
        const glm::mat3 basis(placement);
        if (!(std::abs(glm::determinant(basis)) > 1e-12f))
            throw std::invalid_argument("Cloth requires invertible model placement");

        const glm::vec3 worldUp(0, 1, 0);
        const auto      inverse     = glm::inverse(basis);
        const auto      up          = glm::normalize(glm::transpose(basis) * worldUp);
        const auto      down        = inverse * -worldUp;
        const glm::vec3 translation = previousPlacement[3] - placement[3];
        const auto      origin      = inverse * translation;
        const auto      relative    = inverse * glm::mat3(previousPlacement);
        const bool      moved       = previousPlacement != placement;
        const bool      teleported  = glm::length(translation) > TeleportDistance;
        const auto      surfaces    = instance.clothGarments();
        const double    elapsed     = seconds > MaxFrameSeconds ? 0.0 : std::min(seconds, MaxSteps * StepSeconds);
        if (teleported || seconds > MaxFrameSeconds)
            remainder = 0;

        const bool willStep = remainder + elapsed >= StepSeconds;
        for (size_t order = 0; order < states.size(); ++order)
        {
            const auto  index     = pattern->solveOrder[order];
            auto&       state     = states[index];
            const auto& garment   = pattern->garments[index];
            const auto& surface   = surfaces[index];
            const auto& animation = instance.animationOccurrences()[garment.hierarchyUse];
            const bool  restart   = state.reset || state.seekRevision != animation.seekRevision() ||
                                    seconds > MaxFrameSeconds || (teleported && !state.points.empty());
            if (restart || !state.settings.enabled)
            {
                if (!state.points.empty())
                    instance.clearClothSurface(index);
                state.points.clear();
                state.displayed.clear();
                state.stepMilliseconds = 0;
                state.previous.clear();
                state.reset = false;
                if (!state.settings.enabled)
                {
                    layers[order] = {};
                    continue;
                }
            }

            std::swap(state.pose, state.lastPose);
            auto& current = state.pose;
            auto& last    = state.lastPose;
            current.targets.resize(surface.particles.size());
            instance.sampleClothTargets(index, current.targets);
            current.segments.resize(garment.contacts.size());
            for (size_t i = 0; i < garment.contacts.size(); ++i)
            {
                const auto& contact = garment.contacts[i];
                const auto& bone    = animation.pose().modelTransforms[contact.node];
                current.segments[i] = {glm::vec3(bone * glm::vec4(contact.start, 1)),
                                       glm::vec3(bone * glm::vec4(contact.end, 1))};
            }

            const bool spawn = state.points.empty();
            const bool cut   = state.cutRevision != animation.cutRevision();
            if (spawn)
            {
                last         = current;
                state.points = current.targets;
                state.velocity.assign(state.points.size(), glm::vec3(0));
                state.freeMotion.assign(state.points.size(), glm::vec3(0));
                state.anchors   = current;
                state.displayed = current.targets;
            }
            else
            {
                // Follow a cut by the painted weight. Free particles keep their world position.
                if (cut)
                {
                    for (size_t i = 0; i < state.points.size(); ++i)
                    {
                        const auto offset = current.targets[i] - last.targets[i];
                        state.points[i] += surface.particles[i].pin * offset;
                        state.anchors.targets[i] += offset;
                    }
                    state.anchors.segments = current.segments;
                    last                   = current;
                }
                // Express the previous sample and free motion in the new model frame.
                // Translating the points but only rotating the velocities preserves world momentum.
                if (moved)
                {
                    // Resolve the three basis columns once for all particles in this garment.
                    const auto& x        = relative[0];
                    const auto& y        = relative[1];
                    const auto& z        = relative[2];
                    const auto  reorient = [&](const glm::vec3& v)
                    {
                        return glm::vec3(x.x * v.x + y.x * v.y + z.x * v.z,
                                         x.y * v.x + y.y * v.y + z.y * v.z,
                                         x.z * v.x + y.z * v.y + z.z * v.z);
                    };
                    const auto reposition = [&](glm::vec3& point)
                    {
                        point = reorient(point);
                        point.x += origin.x;
                        point.y += origin.y;
                        point.z += origin.z;
                    };
                    for (auto& point : state.points)
                        reposition(point);
                    for (auto& target : state.anchors.targets)
                        reposition(target);
                    for (auto& velocity : state.velocity)
                        velocity = reorient(velocity);
                    if (willStep)
                    {
                        for (auto& target : last.targets)
                            reposition(target);
                    }
                    else
                    {
                        for (auto& motion : state.freeMotion)
                            motion = reorient(motion);
                    }
                    for (auto* pose : {&last, &state.anchors})
                        for (auto& segment : pose->segments)
                        {
                            reposition(segment.start);
                            reposition(segment.end);
                        }
                }
            }
            state.refresh = !restart && (elapsed > 0 || (!spawn && (moved || cut || current.targets != last.targets)));
            // A cut or turn between ticks invalidates the previous model-space fold directions.
            // A turn preserves the pairs, so only their directions need to follow the model frame.
            // Display now interpolates solved layers. Fold directions are sampled only on ticks.
            if (willStep && garment.innerSurface && !state.refresh)
                layers[order].refit(garment.mesh, state.displayed, {}, state.settings.thicknessMm * 0.001f);
            state.cutRevision  = animation.cutRevision();
            state.seekRevision = animation.seekRevision();
        }

        return {surfaces, up, down, origin, elapsed};
    }

    void ClothComponent::solve(const Frame& frame)
    {
        const auto& [surfaces, up, down, origin, elapsed] = frame;
        // All layers share a tick. Finish the inner surface before sampling it for an outer garment.
        remainder += elapsed;
        while (remainder >= StepSeconds)
        {
            remainder -= StepSeconds;
            // Sample the fixed tick within this frame, including time left from the previous frame.
            const float fraction = static_cast<float>(1.0 - remainder / elapsed);
            for (size_t order = 0; order < states.size(); ++order)
            {
                const auto index = pattern->solveOrder[order];
                auto&      state = states[index];
                if (!state.settings.enabled || !state.refresh)
                    continue;

                const auto start = std::chrono::steady_clock::now();
                const auto& garment = pattern->garments[index];
                const auto  inner   = std::span<const ClothLayer>(layers).first(garment.innerCount);
                for (size_t i = 0; i < state.points.size(); ++i)
                {
                    const auto target = glm::mix(state.lastPose.targets[i], state.pose.targets[i], fraction);
                    // Subtract the animated part of this step before adding the solved particle motion.
                    state.freeMotion[i]      = surfaces[index].particles[i].pin * (state.anchors.targets[i] - target);
                    state.anchors.targets[i] = target;
                }
                state.sampleContacts(garment, fraction);
                const float floor = state.previous.empty() ? 0.0f : glm::dot(up, origin) * (1 - fraction);
                state.step(garment, surfaces[index], down * state.settings.gravity, up, floor, inner, layers[order]);
                if (garment.innerSurface)
                    layers[order].refit(
                        garment.mesh, state.points, state.previous, state.settings.thicknessMm * 0.001f);

                const auto  duration = std::chrono::steady_clock::now() - start;
                const float cost     = std::chrono::duration<float, std::milli>(duration).count();
                state.stepMilliseconds =
                    state.stepMilliseconds == 0 ? cost : std::lerp(state.stepMilliseconds, cost, 0.05f);
            }
        }

        // Pinned particles follow the evaluated pose even between fixed steps.
        // Never feed the fractional prediction back into the solver.
        // Interpolate the free motion of all layers together, keeping body and floor contacts current.
        const float lag = static_cast<float>(1 - remainder / StepSeconds);
        for (size_t order = 0; order < states.size(); ++order)
        {
            const auto index = pattern->solveOrder[order];
            auto&      state = states[index];
            if (!state.settings.enabled)
                continue;
            const auto& garment = pattern->garments[index];
            const auto& surface = surfaces[index];
            const auto& current = state.pose;
            if (state.refresh)
            {
                state.sampleContacts(garment, 1);
                for (size_t i = 0; i < state.points.size(); ++i)
                {
                    auto&       point = state.displayed[i];
                    const float pin   = surface.particles[i].pin;
                    if (pin == 1)
                        point = current.targets[i];
                    else
                    {
                        const auto& target = current.targets[i];
                        const auto& anchor = state.anchors.targets[i];
                        const auto& solved = state.points[i];
                        const auto& motion = state.freeMotion[i];
                        point.x            = solved.x + pin * (target.x - anchor.x) - lag * motion.x;
                        point.y            = solved.y + pin * (target.y - anchor.y) - lag * motion.y;
                        point.z            = solved.z + pin * (target.z - anchor.z) - lag * motion.z;
                        state.projectContacts(point, up, 0, {});
                    }
                }
            }
        }
    }

    void ClothComponent::publish(GtsModelInstance& instance, const glm::mat4& placement)
    {
        for (const auto index : pattern->solveOrder)
        {
            const auto& state = states[index];
            if (state.settings.enabled)
                instance.setClothSurface(index, state.pose.targets, state.displayed);
        }
        previousPlacement = placement;
    }

    void ClothComponent::advance(GtsModelInstance& instance, const glm::mat4& placement, double seconds)
    {
        solve(sample(instance, placement, seconds));
        publish(instance, placement);
    }

    void advanceCloth(ECSWorld& world, double seconds)
    {
        struct Subject
        {
            ClothComponent&   cloth;
            GtsModelInstance& instance;
            const glm::mat4&  placement;
        };
        std::optional<Subject> first;
        world.forEach<ClothComponent, ModelInstanceComponent, WorldTransformComponent>(
            [&](Entity,
                ClothComponent&                cloth,
                const ModelInstanceComponent&  model,
                const WorldTransformComponent& transform)
            {
                if (!model.instance)
                    throw std::invalid_argument("Cloth needs a model instance");
                // Multiple placements of the same model instance publish to one surface.
                if (first && &first->instance == model.instance.get())
                {
                    first->cloth.advance(first->instance, first->placement, seconds);
                    first.reset();
                }
                if (!first)
                {
                    first.emplace(cloth, *model.instance, transform.matrix);
                    return;
                }

                // Sample and publish in world order. Only independent garment state
                // and immutable surface data are used by the worker.
                // Reuse one worker per calling thread. Dispatch joins before either placement is published.
                static thread_local ThreadPool worker(1);
                const std::array               subjects{*first, Subject{cloth, *model.instance, transform.matrix}};
                const std::array               frames{first->cloth.sample(first->instance, first->placement, seconds),
                                                      cloth.sample(*model.instance, transform.matrix, seconds)};
                std::array<std::exception_ptr, 2> errors{};
                worker.parallelFor(2,
                                   [&](uint32_t i)
                                   {
                                       try
                                       {
                                           subjects[i].cloth.solve(frames[i]);
                                       }
                                       catch (...)
                                       {
                                           errors[i] = std::current_exception();
                                       }
                                   });
                for (size_t i = 0; i < subjects.size(); ++i)
                {
                    if (errors[i])
                        std::rethrow_exception(errors[i]);
                    const auto& subject = subjects[i];
                    subject.cloth.publish(subject.instance, subject.placement);
                }
                first.reset();
            });
        if (first)
            first->cloth.advance(first->instance, first->placement, seconds);
    }
} // namespace gts::physics
