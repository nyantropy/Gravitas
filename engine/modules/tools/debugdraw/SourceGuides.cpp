#include "SourceGuides.h"

#include <cmath>
#include <numbers>
#include "BoundsComponent.h"
#include "DebugDrawBatchPrimitives.h"
#include "ECSWorld.h"
#include "HiddenVisualComponent.h"
#include "ParticleEmitterComponent.h"
#include "ParticleEffectComponent.h"
#include "PointLightComponent.h"
#include "WorldTransformComponent.h"

namespace gts::tools
{
    void drawSourceGuides(const ECSWorld&                              world,
                          Entity                                       selected,
                          const debugdraw::DebugDrawSettingsComponent& settings,
                          debugdraw::DebugDrawQueueComponent&          queue)
    {
        if (!world.hasComponent<WorldTransformComponent>(selected) ||
            world.hasComponent<rendering::HiddenVisualComponent>(selected))
            return;

        using debugdraw::DebugDrawColor;
        const auto&     matrix = world.getComponent<WorldTransformComponent>(selected).matrix;
        const glm::vec3 center(matrix[3]);
        const float     thickness = settings.lineThickness * .5f;
        const auto      circle    = [&](glm::vec3 origin, glm::vec3 u, glm::vec3 v, DebugDrawColor color)
        {
            constexpr int segments = 48;
            auto          previous = origin + u;
            for (int i = 1; i <= segments; ++i)
            {
                const float angle = 2.f * std::numbers::pi_v<float> * i / segments;
                const auto  next  = origin + u * std::cos(angle) + v * std::sin(angle);
                debugdraw::line(queue, previous, next, color, thickness);
                previous = next;
            }
        };
        const auto sphere = [&](const glm::mat3& basis, float radius, DebugDrawColor color)
        {
            for (int axis = 0; axis < 3; ++axis)
                circle(center, basis[axis] * radius, basis[(axis + 1) % 3] * radius, color);
        };

        // Light range is measured in world units. Spawn volumes use the emitter's full linear transform.
        if (settings.overlays[debugdraw::Lights] && world.hasComponent<PointLightComponent>(selected))
            sphere(glm::mat3(1.f), world.getComponent<PointLightComponent>(selected).range, DebugDrawColor::Yellow);

        if (!settings.overlays[debugdraw::ParticleEffects])
            return;

        const glm::mat3 basis(matrix);
        constexpr auto  color = DebugDrawColor::Purple;
        rendering::visitParticleEmitters(
            world,
            selected,
            [&](const ParticleEmitterComponent& emitter)
            {
                switch (emitter.shape)
                {
                case ParticleEmitterShape::Box:
                    debugdraw::bounds(queue, matrix, {-emitter.boxExtents, emitter.boxExtents}, color, thickness);
                    break;
                case ParticleEmitterShape::Sphere:
                    sphere(basis, emitter.sphereRadius, color);
                    break;
                case ParticleEmitterShape::Disc:
                    circle(center, basis[0] * emitter.discRadius, basis[2] * emitter.discRadius, color);
                    break;
                case ParticleEmitterShape::Ring:
                    if (emitter.ringInnerRadius > 0.f)
                        circle(center, basis[0] * emitter.ringInnerRadius, basis[2] * emitter.ringInnerRadius, color);
                    circle(center, basis[0] * emitter.ringOuterRadius, basis[2] * emitter.ringOuterRadius, color);
                    break;
                case ParticleEmitterShape::Cylinder:
                {
                    const auto x = basis[0] * emitter.cylinderRadius;
                    const auto z = basis[2] * emitter.cylinderRadius;
                    const auto y = basis[1] * (.5f * emitter.cylinderHeight);
                    circle(center + y, x, z, color);
                    circle(center - y, x, z, color);
                    for (const auto& offset : {x, -x, z, -z})
                        debugdraw::line(queue, center + offset - y, center + offset + y, color, thickness);
                    break;
                }
                }
            });
    }
} // namespace gts::tools
