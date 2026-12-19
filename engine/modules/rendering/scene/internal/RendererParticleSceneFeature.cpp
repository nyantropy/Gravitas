#include "RendererParticleSceneFeature.h"

#include "RendererExecutionInputs.h"

#include "ECSWorld.h"
#include "ParticleEffectHotReloadSystem.h"
#include "ParticleEmitterSystem.h"

namespace gts::rendering
{
    void installRendererParticleSceneFeature(ECSWorld& world, const RendererExecutionInputs& execution)
    {
        if (!world.hasConfiguredDefaultExecutionSelection())
            world.configureDefaultExecutionSelection(execution.defaultSelection);
        world.addControllerSystem<ParticleEffectHotReloadSystem>(execution.particles);
        world.addControllerSystem<ParticleEmitterSystem>(execution.particles);
    }
} // namespace gts::rendering
