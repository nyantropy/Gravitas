#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "ECSControllerSystem.h"

#include "FrustumCuller.h"
#include "ParticleEmitterComponent.h"
#include "ParticleEmitterRuntimeComponent.h"
#include "ParticleFrameData.h"
#include "Entity.h"
#include "GlmConfig.h"
#include "ResourceTypes.h"

struct WorldTransformComponent;

class ParticleEmitterSystem : public ECSControllerSystem
{
    public:
    struct Metrics
    {
        float runtimeMaintenanceCpuMs = 0.0f;
        float setupCpuMs              = 0.0f;
        float policyCpuMs             = 0.0f;
        float simulationCpuMs         = 0.0f;
        float boundsVisibilityCpuMs   = 0.0f;
        float extractionCpuMs         = 0.0f;
        float frameBuildCpuMs         = 0.0f;
        float totalCpuMs              = 0.0f;

        uint32_t emitterCount               = 0;
        uint32_t visibleEmitterCount        = 0;
        uint32_t culledEmitterCount         = 0;
        uint32_t simulatedParticleCount     = 0;
        uint32_t renderedParticleCount      = 0;
        uint32_t budgetClippedParticleCount = 0;
    };

    static void setDetailedMetricsEnabled(bool enabled);

    static Metrics getLastMetrics();

    void update(const EcsControllerContext& ctx) override;

    private:
    struct CameraInfo
    {
        view_id_type  viewID     = 0;
        glm::mat4     viewMatrix = glm::mat4(1.0f);
        glm::mat4     projMatrix = glm::mat4(1.0f);
        FrustumPlanes frustum{};
        glm::vec3     position = {0.0f, 0.0f, 0.0f};
    };

    struct EmitterTransform
    {
        glm::mat4 worldMatrix        = glm::mat4(1.0f);
        glm::mat4 inverseWorldMatrix = glm::mat4(1.0f);
        glm::mat3 worldLinear        = glm::mat3(1.0f);
        glm::vec3 origin             = {0.0f, 0.0f, 0.0f};
    };

    struct BudgetFrame
    {
        uint32_t maxSimulatedParticles = 0;
        uint32_t maxSpawnedPerFrame    = 0;
        float    totalWeight           = 0.0f;
    };

    struct EmitterFramePolicy
    {
        uint32_t maxParticles     = 1;
        uint32_t maxSpawnPerFrame = std::numeric_limits<uint32_t>::max();
        bool     simulate         = true;
        float    spawnScale       = 1.0f;
    };

    struct ExtractedParticle
    {
        ParticleInstance  instance;
        texture_id_type   textureID = 0;
        ParticleBlendMode blendMode = ParticleBlendMode::Alpha;
    };

    struct ExtractedMeshParticle
    {
        ParticleMeshInstance instance;
        mesh_id_type         meshID    = 0;
        texture_id_type      textureID = 0;
        ParticleBlendMode    blendMode = ParticleBlendMode::Alpha;
    };

    std::vector<ExtractedParticle>     alphaParticles;
    std::vector<ExtractedParticle>     additiveParticles;
    std::vector<ExtractedMeshParticle> alphaMeshParticles;
    std::vector<ExtractedMeshParticle> additiveMeshParticles;

    static float elapsedMs(std::chrono::steady_clock::time_point start, std::chrono::steady_clock::time_point end);

    static Metrics& lastMetricsStorage();

    static CameraInfo resolveActiveCamera(ECSWorld& world);

    static float emitterBudgetWeight(const ParticleEmitterComponent& emitter);

    static uint32_t
    budgetShare(uint32_t globalBudget, float totalWeight, const ParticleEmitterComponent& emitter, uint32_t requested);

    static float distanceLodScale(float distance, float nearDistance, float farDistance, float minScale);

    static void refreshRuntimeBounds(const ParticleEmitterComponent&  emitter,
                                     ParticleEmitterRuntimeComponent& runtime,
                                     const EmitterTransform&          transform);

    static void applyVisibilityPolicy(const ParticleEmitterComponent&  emitter,
                                      ParticleEmitterRuntimeComponent& runtime,
                                      const EmitterTransform&          transform,
                                      const CameraInfo&                camera);

    static void updateEmitter(const EcsControllerContext&      ctx,
                              const ParticleEmitterComponent&  emitter,
                              ParticleEmitterRuntimeComponent& runtime,
                              const EmitterTransform&          transform,
                              float                            dt,
                              const EmitterFramePolicy&        policy);

    static void spawnParticles(const ParticleEmitterComponent&  emitter,
                               ParticleEmitterRuntimeComponent& runtime,
                               const EmitterTransform&          transform,
                               uint32_t                         count,
                               uint32_t                         maxParticles);

    static void spawnBursts(const ParticleEmitterComponent&  emitter,
                            ParticleEmitterRuntimeComponent& runtime,
                            const EmitterTransform&          transform,
                            float                            previousLocalAge,
                            float                            localAge,
                            bool                             loopWrapped,
                            uint32_t                         maxParticles,
                            uint32_t                         maxSpawnPerFrame);

    static void applyForces(const ParticleEmitterComponent& emitter,
                            const EmitterTransform&         transform,
                            ParticleState&                  particle,
                            float                           dt);

    static void removeParticleAt(ParticleEmitterRuntimeComponent& runtime, size_t index);

    static bool applyCollision(const ParticleEmitterComponent&  emitter,
                               ParticleEmitterRuntimeComponent& runtime,
                               ParticleState&                   particle,
                               glm::vec3&                       eventPosition,
                               bool&                            killed);

    static void spawnEventParticles(const ParticleEmitterComponent&  emitter,
                                    ParticleEmitterRuntimeComponent& runtime,
                                    const EmitterTransform&          transform,
                                    const glm::vec3&                 position,
                                    uint32_t                         count,
                                    uint32_t                         maxParticles);

    static void spawnParticle(const ParticleEmitterComponent&  emitter,
                              ParticleEmitterRuntimeComponent& runtime,
                              const EmitterTransform&          transform,
                              const glm::vec3*                 positionOverride);

    void extractEmitter(const ParticleEmitterComponent&        emitter,
                        const ParticleEmitterRuntimeComponent& runtime,
                        const EmitterTransform&                transform,
                        const CameraInfo&                      camera);

    static void applyVelocityStretch(const ParticleEmitterComponent& emitter,
                                     const ParticleState&            particle,
                                     const EmitterTransform&         transform,
                                     const CameraInfo&               camera,
                                     ParticleInstance&               instance);

    void buildFrameData(ParticleFrameData& frameData, ParticleBudgetState& budget);

    static void appendParticles(ParticleFrameData& frameData, const std::vector<ExtractedParticle>& particles);

    static void appendMeshParticles(ParticleFrameData& frameData, const std::vector<ExtractedMeshParticle>& particles);

    static bool detailedMetricsEnabled;
};
