#pragma once

#include "UiTypes.h"

namespace gts::ui::detail
{
    UiRect intersectRect(const UiRect& a, const UiRect& b);
    bool   isEmptyRect(const UiRect& rect);
} // namespace gts::ui::detail
