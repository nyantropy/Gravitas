#include "BuiltinExecutionGroups.h"
#include "EcsExecutionSelection.h"

const char* ecsSystemGroupName(EcsSystemGroup group)
{
    switch (group)
    {
    case gts::execution::groups::Always:
        return "Always";
    case gts::execution::groups::Gameplay:
        return "Gameplay";
    case gts::execution::groups::Physics:
        return "Physics";
    case gts::execution::groups::Camera:
        return "Camera";
    case gts::execution::groups::RenderPrep:
        return "RenderPrep";
    case gts::execution::groups::Particles:
        return "Particles";
    case gts::execution::groups::Animation:
        return "Animation";
    case gts::execution::groups::Audio:
        return "Audio";
    case gts::execution::groups::Ui:
        return "Ui";
    case gts::execution::groups::Dialogue:
        return "Dialogue";
    case gts::execution::groups::VN:
        return "VN";
    case gts::execution::groups::Tools:
        return "Tools";
    }
    return "Unknown";
}
