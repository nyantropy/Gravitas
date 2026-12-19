#include "QueueFamilyIndices.h"

bool QueueFamilyIndices::isComplete(bool requirePresentFamily) const
{
    return graphicsFamily.has_value() && (!requirePresentFamily || presentFamily.has_value());
}
