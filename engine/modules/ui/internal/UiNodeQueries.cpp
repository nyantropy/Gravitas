#include "UiNodeQueries.h"

#include <variant>
#include "UiDocument.h"
#include <algorithm>

namespace gts::ui::detail
{
    bool containsUiPoint(const UiRect& rect, float x, float y)
    {
        return x >= rect.x && y >= rect.y && x <= rect.x + rect.width && y <= rect.y + rect.height;
    }

    bool isUiNodeVisibleAndEnabled(const UiDocument& document, UiHandle handle)
    {
        const UiNode* node = document.findNode(handle);
        while (node != nullptr)
        {
            if (!node->state.visible || !node->state.enabled)
                return false;

            if (node->parent == UI_INVALID_HANDLE)
                return true;

            node = document.findNode(node->parent);
        }

        return false;
    }

    bool isSameValidUiHandle(UiHandle lhs, UiHandle rhs)
    {
        return lhs != UI_INVALID_HANDLE && lhs == rhs;
    }

    std::string uiPayloadText(const UiNodePayload& payload)
    {
        if (const auto* text = std::get_if<UiTextData>(&payload))
            return text->text;
        if (const auto* image = std::get_if<UiImageData>(&payload))
            return image->imageAsset;
        if (const auto* slice = std::get_if<UiNineSliceData>(&payload))
            return slice->imageAsset;
        return {};
    }

    UiRect intersectUiRects(const UiRect& a, const UiRect& b)
    {
        const float left   = std::max(a.x, b.x);
        const float top    = std::max(a.y, b.y);
        const float right  = std::min(a.x + a.width, b.x + b.width);
        const float bottom = std::min(a.y + a.height, b.y + b.height);

        if (right <= left || bottom <= top)
            return {left, top, 0.0f, 0.0f};

        return {left, top, right - left, bottom - top};
    }
} // namespace gts::ui::detail
