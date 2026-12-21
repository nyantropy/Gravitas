#include "ParticleEmitterSystem.h"

#include "IResourceProvider.h"
#include "RenderingControllerContext.h"
#include <algorithm>
#include <chrono>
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
    const glm::mat4 model = emitter.localSpace ? transform.worldMatrix : glm::mat4(1.0f);

    const float strength = std::isfinite(emitter.emissionStrength) ? std::max(0.0f, emitter.emissionStrength) : 1.0f;
    const glm::vec4 emission{strength, strength, strength, 1.0f};
    for (const ParticleState& particle : runtime.particles)
    {
        const float normalizedAge = glm::clamp(particle.age / std::max(0.01f, particle.lifetime), 0.0f, 1.0f);
        glm::vec4   color =
            particle.tint * ParticleEmitterMath::evaluateColorCurve(emitter.colorOverLifetime, normalizedAge);
        color.a *= ParticleEmitterMath::evaluateFloatCurve(emitter.alphaOverLifetime, normalizedAge, 1.0f);
        color.a *= emitter.intensity;
        color = glm::clamp(color, glm::vec4(0.0f), glm::vec4(1.0f)) * emission;
        if (color.a <= 0.001f)
            continue;

        const glm::vec3 worldPosition = glm::vec3(model * glm::vec4(particle.position, 1.0f));
        const glm::vec4 viewPosition  = camera.viewMatrix * glm::vec4(worldPosition, 1.0f);
        const float     particleSize =
            std::max(0.001f, ParticleEmitterMath::evaluateFloatCurve(emitter.sizeOverLifetime, normalizedAge, 0.5f)) *
            particle.sizeScale * std::max(0.0f, emitter.runtime.effectScale) * std::max(0.0f, runtime.lodRenderScale);

        if (emitter.primitive == ParticlePrimitive::Mesh)
        {
            if (runtime.meshID == 0)
                continue;

            glm::mat4 particleModel = emitter.localSpace ? transform.worldMatrix : glm::mat4(1.0f);
            particleModel           = glm::translate(particleModel, particle.position);
            particleModel           = glm::rotate(particleModel, particle.meshRotation.x, {1.0f, 0.0f, 0.0f});
            particleModel           = glm::rotate(particleModel, particle.meshRotation.y, {0.0f, 1.0f, 0.0f});
            particleModel           = glm::rotate(particleModel, particle.meshRotation.z, {0.0f, 0.0f, 1.0f});
            particleModel = glm::scale(particleModel, glm::max(emitter.meshScale * particleSize, glm::vec3(0.001f)));

            ParticleMeshInstance instance;
            instance.modelMatrix = particleModel;
            instance.color       = color;
            instance.depth       = -viewPosition.z;
            instance.importance  = runtime.importanceScore;

            ExtractedMeshParticle extracted;
            extracted.instance  = instance;
            extracted.meshID    = runtime.meshID;
            extracted.textureID = runtime.textureID;
            extracted.blendMode = emitter.blend;

            if (emitter.blend == ParticleBlendMode::Additive)
                additiveMeshParticles.push_back(extracted);
            else
                alphaMeshParticles.push_back(extracted);
            continue;
        }

        ParticleInstance instance;
        instance.worldPosition      = worldPosition;
        instance.size               = {particleSize * particle.aspectRatio, particleSize};
        instance.color              = color;
        instance.uvRect             = ParticleEmitterMath::computeFlipbookUv(emitter, particle, normalizedAge);
        instance.rotation           = particle.rotation;
        instance.depth              = -viewPosition.z;
        instance.softness           = std::max(0.0f, emitter.softness);
        instance.spriteEdgeSoftness = glm::clamp(emitter.spriteEdgeSoftness, 0.0f, 1.0f);
        instance.importance         = runtime.importanceScore;
        instance.spriteShape        = emitter.spriteShape;
        applyVelocityStretch(emitter, particle, transform, camera, instance);

        ExtractedParticle extracted;
        extracted.instance  = instance;
        extracted.textureID = runtime.textureID;
        extracted.blendMode = emitter.blend;

        if (emitter.blend == ParticleBlendMode::Additive)
            additiveParticles.push_back(extracted);
        else
            alphaParticles.push_back(extracted);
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

    const glm::mat3 modelRotation  = emitter.localSpace ? transform.worldLinear : glm::mat3(1.0f);
    const glm::vec3 worldVelocity  = modelRotation * particle.velocity;
    const glm::vec3 viewVelocity   = glm::mat3(camera.viewMatrix) * worldVelocity;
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
