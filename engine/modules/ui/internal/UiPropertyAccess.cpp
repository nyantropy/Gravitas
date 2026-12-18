#include "UiPropertyAccess.h"

#include <variant>

#include <algorithm>

#include "UiDocument.h"
#include "UiNode.h"

namespace gts::ui::detail
{
    bool setUiAnimationProperty(UiDocument&             document,
                                UiHandle                target,
                                UiAnimationProperty     property,
                                const UiAnimationValue& value)
    {
        const UiNode* node = document.findNode(target);
        if (node == nullptr)
            return false;

        switch (property)
        {
        case UiAnimationProperty::Opacity:
        {
            const auto* opacity = std::get_if<float>(&value);
            if (opacity == nullptr)
                return false;
            UiStyle style    = node->style;
            style.useOpacity = true;
            style.opacity    = std::clamp(*opacity, 0.0f, 1.0f);
            return document.setStyle(target, style);
        }

        case UiAnimationProperty::BackgroundColor:
        {
            const auto* color = std::get_if<UiColor>(&value);
            if (color == nullptr)
                return false;
            UiStyle style            = node->style;
            style.useBackgroundColor = true;
            style.backgroundColor    = *color;
            return document.setStyle(target, style);
        }

        case UiAnimationProperty::ForegroundColor:
        {
            const auto* color = std::get_if<UiColor>(&value);
            if (color == nullptr)
                return false;
            UiStyle style            = node->style;
            style.useForegroundColor = true;
            style.foregroundColor    = *color;
            return document.setStyle(target, style);
        }

        case UiAnimationProperty::RectColor:
        {
            const auto* color = std::get_if<UiColor>(&value);
            auto*       rect  = std::get_if<UiRectData>(&node->payload);
            if (color == nullptr || rect == nullptr)
                return false;
            UiRectData data = *rect;
            data.color      = *color;
            return document.setPayload(target, data);
        }

        case UiAnimationProperty::TextColor:
        {
            const auto* color = std::get_if<UiColor>(&value);
            auto*       text  = std::get_if<UiTextData>(&node->payload);
            if (color == nullptr || text == nullptr)
                return false;
            UiTextData data = *text;
            data.color      = *color;
            return document.setPayload(target, data);
        }

        case UiAnimationProperty::ImageTint:
        {
            const auto* color = std::get_if<UiColor>(&value);
            auto*       image = std::get_if<UiImageData>(&node->payload);
            if (color == nullptr || image == nullptr)
                return false;
            UiImageData data = *image;
            data.tint        = *color;
            return document.setPayload(target, data);
        }

        case UiAnimationProperty::NineSliceTint:
        {
            const auto* color = std::get_if<UiColor>(&value);
            auto*       slice = std::get_if<UiNineSliceData>(&node->payload);
            if (color == nullptr || slice == nullptr)
                return false;
            UiNineSliceData data = *slice;
            data.tint            = *color;
            return document.setPayload(target, data);
        }

        case UiAnimationProperty::LayoutOffsetMin:
        {
            const auto* vec = std::get_if<UiVec2>(&value);
            if (vec == nullptr)
                return false;
            UiLayoutSpec layout = node->layout;
            layout.offsetMin    = *vec;
            return document.setLayout(target, layout);
        }

        case UiAnimationProperty::LayoutOffsetMax:
        {
            const auto* vec = std::get_if<UiVec2>(&value);
            if (vec == nullptr)
                return false;
            UiLayoutSpec layout = node->layout;
            layout.offsetMax    = *vec;
            return document.setLayout(target, layout);
        }

        case UiAnimationProperty::LayoutAnchorMin:
        {
            const auto* vec = std::get_if<UiVec2>(&value);
            if (vec == nullptr)
                return false;
            UiLayoutSpec layout = node->layout;
            layout.positionMode = UiPositionMode::Anchored;
            layout.widthMode    = UiSizeMode::FromAnchors;
            layout.heightMode   = UiSizeMode::FromAnchors;
            layout.anchorMin    = *vec;
            return document.setLayout(target, layout);
        }

        case UiAnimationProperty::LayoutAnchorMax:
        {
            const auto* vec = std::get_if<UiVec2>(&value);
            if (vec == nullptr)
                return false;
            UiLayoutSpec layout = node->layout;
            layout.positionMode = UiPositionMode::Anchored;
            layout.widthMode    = UiSizeMode::FromAnchors;
            layout.heightMode   = UiSizeMode::FromAnchors;
            layout.anchorMax    = *vec;
            return document.setLayout(target, layout);
        }

        case UiAnimationProperty::LayoutFixedSize:
        {
            const auto* vec = std::get_if<UiVec2>(&value);
            if (vec == nullptr)
                return false;
            UiLayoutSpec layout = node->layout;
            layout.widthMode    = UiSizeMode::Fixed;
            layout.heightMode   = UiSizeMode::Fixed;
            layout.fixedWidth   = std::max(0.0f, vec->x);
            layout.fixedHeight  = std::max(0.0f, vec->y);
            return document.setLayout(target, layout);
        }

        case UiAnimationProperty::LayoutContentOffset:
        {
            const auto* vec = std::get_if<UiVec2>(&value);
            if (vec == nullptr)
                return false;
            UiLayoutSpec layout  = node->layout;
            layout.contentOffset = *vec;
            return document.setLayout(target, layout);
        }
        }

        return false;
    }
} // namespace gts::ui::detail
