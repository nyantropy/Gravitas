#include "UiAnimationTypes.h"

bool UiAnimationFrameResult::changed() const
{
    return updated > 0 || completed > 0 || cancelled > 0;
}
