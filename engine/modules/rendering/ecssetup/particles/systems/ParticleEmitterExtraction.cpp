#include "ParticleEmitterSystem.h"

#include "IResourceProvider.h"
#include "RenderingControllerContext.h"
#include <algorithm>
#include <cstddef>
#include <cmath>
#include <limits>
#include <vector>
#include "CameraGpuComponent.h"
#include "ECSWorld.h"
#include "FrustumCuller.h"
#include "GraphicsConstants.h"
#include "ParticleEmitterComponent.h"
#include "ParticleEmitterMath.h"
#include "ParticleEmitterRuntimeComponent.h"
#include "ParticleFrameData.h"
#include "RenderCameraSelectionComponent.h"
#include "TransformMatrixHelpers.h"
#include "WorldTransformComponent.h"

namespace
{
    template <typename Key, typename Value>
    Value sampleCurve(const std::vector<Key>& curve, float age, Value Key::* value, Value fallback)
    {
        const auto count = curve.size();
        if (count == 0)
            return fallback;

        const auto* keys = curve.data();
        if (age <= keys[0].t)
            return keys[0].*value;

        for (size_t i = 1; i < count; ++i)
        {
            const auto& next = keys[i];
            if (age > next.t)
                continue;

            // The first key at or after age brackets it with the preceding key.
            const auto& previous = keys[i - 1];
            const float span     = std::max(0.0001f, next.t - previous.t);
            return glm::mix(previous.*value, next.*value, (age - previous.t) / span);
        }
        return keys[count - 1].*value;
    }

    template <typename ParticleVector> void sortByRenderPriority(ParticleVector& particles)
    {
        std::sort(particles.begin(),
                  particles.end(),
                  [](const auto& lhs, const auto& rhs)
                  {
                      if (lhs.instance.importance != rhs.instance.importance)
                          return lhs.instance.importance > rhs.instance.importance;
                      return lhs.instance.depth > rhs.instance.depth;
                  });
    }

    template <typename ParticleVector> void clipParticleVector(ParticleVector& particles, uint32_t& remaining)
    {
        if (remaining == 0u)
        {
            particles.clear();
            return;
        }
        if (particles.size() <= remaining)
        {
            remaining -= static_cast<uint32_t>(particles.size());
            return;
        }

        particles.resize(remaining);
        remaining = 0u;
    }
} // namespace

void ParticleEmitterSystem::extractEmitter(const ParticleEmitterComponent&        emitter,
                                           const ParticleEmitterRuntimeComponent& runtime,
                                           const EmitterTransform&                transform,
                                           const CameraInfo&                      camera)
{
    const bool mesh = emitter.primitive == ParticlePrimitive::Mesh;
    if (runtime.particles.empty() || (mesh && runtime.meshID == 0))
        return;

    const bool additive  = emitter.blend == ParticleBlendMode::Additive;
    auto&      sprites   = additive ? additiveParticles : alphaParticles;
    auto&      meshes    = additive ? additiveMeshParticles : alphaMeshParticles;
    const bool usesAtlas = emitter.flipbook.columns > 1 || emitter.flipbook.rows > 1;
    // The default all-white curve leaves the particle's spawn tint unchanged.
    const bool modulatesTint = std::ranges::any_of(emitter.colorOverLifetime,
                                                   [](const ParticleColorKey& key)
                                                   {
                                                       return key.color != glm::vec4(1.0f);
                                                   });

    ExtractedParticle sprite;
    sprite.textureID                   = runtime.textureID;
    sprite.blendMode                   = emitter.blend;
    sprite.instance.softness           = std::max(0.0f, emitter.softness);
    sprite.instance.spriteEdgeSoftness = glm::clamp(emitter.spriteEdgeSoftness, 0.0f, 1.0f);
    sprite.instance.importance         = runtime.importanceScore;
    sprite.instance.spriteShape        = emitter.spriteShape;

    const float effectScale = std::max(0.0f, emitter.runtime.effectScale);
    const float renderScale = std::max(0.0f, runtime.lodRenderScale);

    const float strength = std::isfinite(emitter.emissionStrength) ? std::max(0.0f, emitter.emissionStrength) : 1.0f;
    const auto  emittedChannel = [strength](float channel)
    {
        return glm::clamp(channel, 0.0f, 1.0f) * strength;
    };

    for (size_t i = 0; i < runtime.particles.size(); ++i)
    {
        const auto& particle = runtime.particles[i];
        // Spawn enforces a positive lifetime and simulation removes expired particles.
        const float normalizedAge = particle.age / particle.lifetime;
        auto        color         = particle.tint;
        if (modulatesTint)
            color *= sampleCurve(emitter.colorOverLifetime, normalizedAge, &ParticleColorKey::color, glm::vec4(1.0f));
        color.a *= sampleCurve(emitter.alphaOverLifetime, normalizedAge, &ParticleFloatKey::value, 1.0f);
        color.a = glm::clamp(color.a * emitter.intensity, 0.0f, 1.0f);
        if (color.a <= 0.001f)
            continue;
        color.r = emittedChannel(color.r);
        color.g = emittedChannel(color.g);
        color.b = emittedChannel(color.b);

        const auto& worldPosition = worldPositions[i];
        const float depth         = -ParticleEmitterMath::projectPoint(camera.depthRow, worldPosition);
        const float particleSize =
            std::max(0.001f, sampleCurve(emitter.sizeOverLifetime, normalizedAge, &ParticleFloatKey::value, 0.5f)) *
            particle.sizeScale * effectScale * renderScale;

        if (mesh)
        {
            glm::mat4 particleModel = emitter.localSpace ? transform.worldMatrix : glm::mat4(1.0f);
            particleModel           = glm::translate(particleModel, particle.position);
            particleModel           = glm::rotate(particleModel, particle.meshRotation.x, {1.0f, 0.0f, 0.0f});
            particleModel           = glm::rotate(particleModel, particle.meshRotation.y, {0.0f, 1.0f, 0.0f});
            particleModel           = glm::rotate(particleModel, particle.meshRotation.z, {0.0f, 0.0f, 1.0f});
            particleModel = glm::scale(particleModel, glm::max(emitter.meshScale * particleSize, glm::vec3(0.001f)));

            ExtractedMeshParticle extracted;
            extracted.instance.modelMatrix = particleModel;
            extracted.instance.color       = color;
            extracted.instance.depth       = depth;
            extracted.instance.importance  = runtime.importanceScore;
            extracted.meshID               = runtime.meshID;
            extracted.textureID            = runtime.textureID;
            extracted.blendMode            = emitter.blend;
            meshes.push_back(extracted);
            continue;
        }

        auto& instance         = sprite.instance;
        instance.worldPosition = worldPosition;
        instance.size          = {particleSize * particle.aspectRatio, particleSize};
        instance.color         = color;
        // A single tile uses the instance's default full-texture rectangle.
        if (usesAtlas)
            instance.uvRect = ParticleEmitterMath::computeFlipbookUv(emitter, particle, normalizedAge);
        instance.rotation = particle.rotation;
        instance.depth    = depth;
        applyVelocityStretch(emitter, particle, transform, camera, instance);
        sprites.push_back(sprite);
    }
}

void ParticleEmitterSystem::applyVelocityStretch(const ParticleEmitterComponent& emitter,
                                                 const ParticleState&            particle,
                                                 const EmitterTransform&         transform,
                                                 const CameraInfo&               camera,
                                                 ParticleInstance&               instance)
{
    if (emitter.runtime.velocityStretch <= 0.0f || camera.viewID == 0)
        return;

    const auto      worldVelocity  = emitter.localSpace ? transform.worldLinear * particle.velocity : particle.velocity;
    const auto      viewVelocity   = camera.viewLinear * worldVelocity;
    const glm::vec2 viewVelocity2D = {viewVelocity.x, viewVelocity.y};
    const float     speed          = glm::length(viewVelocity2D);
    if (speed <= 0.001f)
        return;

    const float stretch =
        std::min(std::max(0.0f, emitter.runtime.velocityStretchMax), speed * emitter.runtime.velocityStretch);
    instance.size.x *= 1.0f + stretch;
    instance.rotation = std::atan2(viewVelocity2D.y, viewVelocity2D.x);
}

void ParticleEmitterSystem::buildFrameData(ParticleFrameData& frameData, ParticleBudgetState& budget)
{
    {
        const uint32_t total = static_cast<uint32_t>(alphaParticles.size() + additiveParticles.size() +
                                                     alphaMeshParticles.size() + additiveMeshParticles.size());
        if (frameData.renderBudget != 0u && total > frameData.renderBudget)
        {

            sortByRenderPriority(alphaParticles);
            sortByRenderPriority(additiveParticles);
            sortByRenderPriority(alphaMeshParticles);
            sortByRenderPriority(additiveMeshParticles);

            uint32_t remaining = frameData.renderBudget;
            clipParticleVector(alphaParticles, remaining);
            clipParticleVector(additiveParticles, remaining);
            clipParticleVector(alphaMeshParticles, remaining);
            clipParticleVector(additiveMeshParticles, remaining);

            const uint32_t kept = static_cast<uint32_t>(alphaParticles.size() + additiveParticles.size() +
                                                        alphaMeshParticles.size() + additiveMeshParticles.size());
            frameData.budgetClippedParticleCount = total - kept;
            budget.budgetClippedEmitters += frameData.budgetClippedParticleCount > 0u ? 1u : 0u;
        }
    }

    std::sort(alphaParticles.begin(),
              alphaParticles.end(),
              [](const ExtractedParticle& lhs, const ExtractedParticle& rhs)
              {
                  return lhs.instance.depth > rhs.instance.depth;
              });

    std::sort(additiveParticles.begin(),
              additiveParticles.end(),
              [](const ExtractedParticle& lhs, const ExtractedParticle& rhs)
              {
                  if (lhs.textureID != rhs.textureID)
                      return lhs.textureID < rhs.textureID;
                  return lhs.instance.depth > rhs.instance.depth;
              });

    std::sort(alphaMeshParticles.begin(),
              alphaMeshParticles.end(),
              [](const ExtractedMeshParticle& lhs, const ExtractedMeshParticle& rhs)
              {
                  return lhs.instance.depth > rhs.instance.depth;
              });

    std::sort(additiveMeshParticles.begin(),
              additiveMeshParticles.end(),
              [](const ExtractedMeshParticle& lhs, const ExtractedMeshParticle& rhs)
              {
                  if (lhs.meshID != rhs.meshID)
                      return lhs.meshID < rhs.meshID;
                  if (lhs.textureID != rhs.textureID)
                      return lhs.textureID < rhs.textureID;
                  return lhs.instance.depth > rhs.instance.depth;
              });

    frameData.instances.reserve(alphaParticles.size() + additiveParticles.size());
    frameData.drawCommands.reserve(alphaParticles.size() + additiveParticles.size());
    frameData.meshInstances.reserve(alphaMeshParticles.size() + additiveMeshParticles.size());
    frameData.meshDrawCommands.reserve(alphaMeshParticles.size() + additiveMeshParticles.size());

    appendParticles(frameData, alphaParticles);
    appendParticles(frameData, additiveParticles);
    appendMeshParticles(frameData, alphaMeshParticles);
    appendMeshParticles(frameData, additiveMeshParticles);
    frameData.renderedParticleCount =
        static_cast<uint32_t>(frameData.instances.size() + frameData.meshInstances.size());
    budget.renderedParticles = frameData.renderedParticleCount;
}

void ParticleEmitterSystem::appendParticles(ParticleFrameData&                    frameData,
                                            const std::vector<ExtractedParticle>& particles)
{
    for (const ExtractedParticle& particle : particles)
    {
        const uint32_t instanceIndex = static_cast<uint32_t>(frameData.instances.size());
        frameData.instances.push_back(particle.instance);

        if (!frameData.drawCommands.empty())
        {
            ParticleDrawCommand& last = frameData.drawCommands.back();
            if (last.textureID == particle.textureID && last.blendMode == particle.blendMode)
            {
                last.instanceCount += 1;
                continue;
            }
        }

        frameData.drawCommands.push_back({particle.textureID, particle.blendMode, instanceIndex, 1u});
    }
}

void ParticleEmitterSystem::appendMeshParticles(ParticleFrameData&                        frameData,
                                                const std::vector<ExtractedMeshParticle>& particles)
{
    for (const ExtractedMeshParticle& particle : particles)
    {
        const uint32_t instanceIndex = static_cast<uint32_t>(frameData.meshInstances.size());
        frameData.meshInstances.push_back(particle.instance);

        if (!frameData.meshDrawCommands.empty())
        {
            ParticleMeshDrawCommand& last = frameData.meshDrawCommands.back();
            if (last.meshID == particle.meshID && last.textureID == particle.textureID &&
                last.blendMode == particle.blendMode)
            {
                last.instanceCount += 1;
                continue;
            }
        }

        frameData.meshDrawCommands.push_back(
            {particle.meshID, particle.textureID, particle.blendMode, instanceIndex, 1u});
    }
}
