#include "UiGeometry.h"

#include <algorithm>

namespace gts::ui::detail
{
    UiRect intersectRect(const UiRect& a, const UiRect& b)
    {
        const float left   = std::max(a.x, b.x);
        const float top    = std::max(a.y, b.y);
        const float right  = std::min(a.x + a.width, b.x + b.width);
        const float bottom = std::min(a.y + a.height, b.y + b.height);
        if (right <= left || bottom <= top)
            return {left, top, 0.0f, 0.0f};
        return {left, top, right - left, bottom - top};
    }

    bool isEmptyRect(const UiRect& rect)
    {
        return rect.width <= 0.0f || rect.height <= 0.0f;
    }
} // namespace gts::ui::detail
