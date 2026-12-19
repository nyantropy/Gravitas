#include "GraphicsRuntimeState.h"

bool GraphicsSettingsApplyResult::accepted() const
{
    return status != GraphicsSettingsApplyStatus::Rejected;
}
