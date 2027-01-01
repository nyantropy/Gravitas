#pragma once

#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "ResourceTypes.h"
#include "UiHandle.h"
#include "UiTypes.h"

struct UiRectPrimitive
{
    UiHandle source = UI_INVALID_HANDLE;
    UiRect   bounds;
    UiRect   clipRect;
    UiColor  color;
    float    cornerRadius   = 0.0f;
    bool     radiusInPixels = false;
};

enum class TextureColorSpace;

struct UiImagePrimitive
{
    UiHandle                         source = UI_INVALID_HANDLE;
    UiRect                           bounds;
    UiRect                           clipRect;
    std::string                      imageAsset;
    texture_id_type                  textureID = 0;
    UiColor                          tint;
    float                            imageAspect = 1.0f;
    float                            rotation    = 0.0f;
    bool                             fitInside   = false;
    std::optional<TextureColorSpace> colorSpace{};
};

struct UiNineSlicePrimitive
{
    UiHandle    source = UI_INVALID_HANDLE;
    UiRect      bounds;
    UiRect      clipRect;
    std::string imageAsset;
    UiColor     tint;
    UiThickness slice;
};

struct UiTextPrimitive
{
    UiHandle          source = UI_INVALID_HANDLE;
    UiRect            bounds;
    UiRect            clipRect;
    std::string       text;
    std::string       fontAsset;
    UiColor           color;
    float             scale           = 1.0f;
    UiTextWrapMode    wrapMode        = UiTextWrapMode::None;
    UiHorizontalAlign horizontalAlign = UiHorizontalAlign::Left;
    UiVerticalAlign   verticalAlign   = UiVerticalAlign::Top;
    int               maxLines        = 0;
    float             lineHeight      = 1.0f;
    float             letterSpacing   = 0.0f;
    float             verticalScale   = 0.0f;
};

struct UiLinePrimitive
{
    UiHandle source = UI_INVALID_HANDLE;
    UiVec2   start;
    UiVec2   end;
    UiRect   clipRect;
    UiColor  color;
    float    thickness = 0.002f;
};

struct UiCirclePrimitive
{
    UiHandle       source = UI_INVALID_HANDLE;
    UiRect         bounds;
    UiRect         clipRect;
    UiColor        color;
    int            segments = 32;
    UiCircleStroke stroke{};
};

using UiVisualPrimitive = std::variant<UiRectPrimitive,
                                       UiImagePrimitive,
                                       UiNineSlicePrimitive,
                                       UiTextPrimitive,
                                       UiLinePrimitive,
                                       UiCirclePrimitive>;

struct UiVisualList
{
    std::vector<UiVisualPrimitive> primitives;
};
