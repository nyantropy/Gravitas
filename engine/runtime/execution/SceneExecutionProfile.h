#pragma once

#include <string>

#include "BuiltinExecutionGroups.h"
#include "FrameBuildMode.h"

enum class TimePolicy
{
    AllRunning,
    GameplayPausedUiRunning,
    GameplayPausedDialogueRunning,
    EverythingPaused
};

// Presentation/time metadata is interpreted outside ECS. TimePolicy remains
// descriptive only; it does not change clocks or engine pause.
struct SceneExecutionPolicy
{
    FrameBuildMode frameBuildMode = FrameBuildMode::FullWorld;
    TimePolicy     timePolicy     = TimePolicy::AllRunning;
};

struct SceneExecutionProfile
{
    std::string    id             = "gameplay";
    EcsSystemMask  enabledSystems = 0;
    FrameBuildMode frameBuildMode = FrameBuildMode::FullWorld;
    TimePolicy     timePolicy     = TimePolicy::AllRunning;

    operator EcsExecutionSelection() const;

    bool contains(EcsSystemGroup group) const;

    static SceneExecutionProfile gameplay();

    static SceneExecutionProfile pauseMenu();
};
