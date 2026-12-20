#include "SceneExecutionPolicy.h"
#include "ECSWorld.h"
#include "SceneExecutionProfile.h"
#include "RendererExecutionInputs.h"

namespace gts::execution
{
    void ensureExecutionPolicy(ECSWorld& world)
    {
        if (!world.hasConfiguredDefaultExecutionSelection())
            world.configureDefaultExecutionSelection(SceneExecutionProfile::gameplay());
    }

    const SceneExecutionPolicy& sceneExecutionPolicy(const ECSWorld& world)
    {
        const auto*                       policy = world.getCurrentExecutionSelection().policy<SceneExecutionPolicy>();
        static const SceneExecutionPolicy defaultPolicy;
        return policy != nullptr ? *policy : defaultPolicy;
    }

    FrameBuildMode selectFrameBuildMode(const EcsExecutionSelection& selection)
    {
        const auto* policy = selection.policy<SceneExecutionPolicy>();
        return policy != nullptr ? policy->frameBuildMode : FrameBuildMode::FullWorld;
    }

    gts::rendering::RendererExecutionInputs rendererExecutionInputs()
    {
        return {SceneExecutionProfile::gameplay(),
                groups::RenderPrep,
                groups::Animation,
                groups::Camera,
                groups::Particles};
    }
} // namespace gts::execution
