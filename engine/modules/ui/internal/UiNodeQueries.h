#pragma once

#include "UiNode.h"

#include <string>

class UiDocument;

namespace gts::ui::detail
{
    UiRect      intersectUiRects(const UiRect& a, const UiRect& b);
    bool        containsUiPoint(const UiRect& rect, float x, float y);
    bool        isUiNodeVisibleAndEnabled(const UiDocument& document, UiHandle handle);
    bool        isSameValidUiHandle(UiHandle lhs, UiHandle rhs);
    std::string uiPayloadText(const UiNodePayload& payload);
} // namespace gts::ui::detail
