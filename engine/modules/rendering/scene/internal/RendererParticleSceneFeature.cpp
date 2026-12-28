#include "RendererParticleSceneFeature.h"

#include "RendererExecutionInputs.h"

#include "ECSWorld.h"
#include "ParticleEffectHotReloadSystem.h"
#include "ParticleEmitterSystem.h"
#include "ParticleEffectComponent.h"
#include "ParticleEffectRegistry.h"
#include "ParticleEffectRuntimeComponent.h"

namespace gts::rendering
{
    void installRendererParticleSceneFeature(ECSWorld& world, const RendererExecutionInputs& execution)
    {
        if (!world.hasConfiguredDefaultExecutionSelection())
            world.configureDefaultExecutionSelection(execution.defaultSelection);
        world.addControllerSystem<ParticleEffectHotReloadSystem>(execution.particles);
        world.addControllerSystem<ParticleEmitterSystem>(execution.particles);
    }

    void appendParticleEffectPaths(const ECSWorld& world, std::vector<std::string>& paths)
    {
        if (world.hasAny<ParticleEffectRegistryComponent>())
            for (const auto& entry : world.getSingleton<ParticleEffectRegistryComponent>().effects)
                paths.push_back(entry.first);
    }

    void bindParticlePreview(ECSWorld& world, Entity entity, const ParticleEffectAsset& asset)
    {
        if (!world.hasComponent<ParticleEffectRuntimeComponent>(entity))
            world.addComponent(entity, ParticleEffectRuntimeComponent{});
        world.getComponent<ParticleEffectRuntimeComponent>(entity).bind(asset, {}, 1u);
    }

    void setParticlePreviewPlayback(ECSWorld& world, Entity entity, bool playing, float timeScale)
    {
        for (auto& layer : world.getComponent<ParticleEffectRuntimeComponent>(entity).layers)
        {
            layer.runtime.playbackTimeScale = timeScale;
            layer.runtime.playbackPaused    = !playing;
        }
    }
} // namespace gts::rendering
