#include "SceneExecutionProfile.h"
#include "BuiltinExecutionGroups.h"
#include "FrameBuildMode.h"

SceneExecutionProfile::operator EcsExecutionSelection() const
{
    return {id, enabledSystems, SceneExecutionPolicy{frameBuildMode, timePolicy}};
}

bool SceneExecutionProfile::contains(EcsSystemGroup group) const
{
    return containsSystemGroup(enabledSystems, group);
}

SceneExecutionProfile SceneExecutionProfile::gameplay()
{
    return {"gameplay",
            gts::execution::groups::Always | gts::execution::groups::Gameplay | gts::execution::groups::Physics |
                gts::execution::groups::Camera | gts::execution::groups::RenderPrep |
                gts::execution::groups::Particles | gts::execution::groups::Animation | gts::execution::groups::Audio |
                gts::execution::groups::Ui | gts::execution::groups::Dialogue | gts::execution::groups::VN |
                gts::execution::groups::Tools,
            FrameBuildMode::FullWorld,
            TimePolicy::AllRunning};
}

SceneExecutionProfile SceneExecutionProfile::pauseMenu()
{
    return {"pause_menu",
            gts::execution::groups::Always | gts::execution::groups::Ui | gts::execution::groups::Audio |
                gts::execution::groups::Tools,
            FrameBuildMode::CachedWorldFrame,
            TimePolicy::GameplayPausedUiRunning};
}
