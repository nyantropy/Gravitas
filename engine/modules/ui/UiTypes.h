#pragma once

#include <array>
#include "EnumName.h"

#include <cstdint>

struct UiVec2
{
    float x = 0.0f;
    float y = 0.0f;

    bool operator==(const UiVec2&) const = default;
};

struct UiColor
{
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;

    bool operator==(const UiColor&) const = default;
};

struct UiCircleStroke
{
    UiColor color;
    UiColor trackColor{0, 0, 0, 0};
    float widthPixels = 0;
    float fraction = 1;
    bool clockwise = true;

    bool operator==(const UiCircleStroke&) const = default;
};

struct UiRect
{
    float x      = 0.0f;
    float y      = 0.0f;
    float width  = 0.0f;
    float height = 0.0f;

    bool operator==(const UiRect&) const = default;
};

struct UiThickness
{
    float left   = 0.0f;
    float top    = 0.0f;
    float right  = 0.0f;
    float bottom = 0.0f;

    bool operator==(const UiThickness&) const = default;
};

enum class UiNodeType : uint8_t
{
    Container = 0,
    Rect,
    Image,
    Text,
    Grid,
    Line,
    Circle,
    NineSlice
};

enum class UiPositionMode : uint8_t
{
    Absolute = 0,
    Anchored
};

inline constexpr std::array uiPositionModeNames{gts::EnumName{UiPositionMode::Absolute, "Absolute"},
                                                gts::EnumName{UiPositionMode::Anchored, "Anchored"}};

enum class UiSizeMode : uint8_t
{
    FromAnchors = 0,
    Fixed
};

inline constexpr std::array uiSizeModeNames{gts::EnumName{UiSizeMode::FromAnchors, "FromAnchors"},
                                            gts::EnumName{UiSizeMode::Fixed, "Fixed"}};

enum class UiClipMode : uint8_t
{
    None = 0,
    ClipChildren
};

inline constexpr std::array uiClipModeNames{gts::EnumName{UiClipMode::None, "None"},
                                            gts::EnumName{UiClipMode::ClipChildren, "ClipChildren"}};

enum class UiTextWrapMode : uint8_t
{
    None = 0,
    Word
};

inline constexpr std::array uiTextWrapModeNames{gts::EnumName{UiTextWrapMode::None, "None"},
                                                gts::EnumName{UiTextWrapMode::Word, "Word"}};

enum class UiHorizontalAlign : uint8_t
{
    Left = 0,
    Center,
    Right
};

inline constexpr std::array uiHorizontalAlignNames{gts::EnumName{UiHorizontalAlign::Left, "Left"},
                                                   gts::EnumName{UiHorizontalAlign::Center, "Center"},
                                                   gts::EnumName{UiHorizontalAlign::Right, "Right"}};

enum class UiVerticalAlign : uint8_t
{
    Top = 0,
    Middle,
    Bottom
};

inline constexpr std::array uiVerticalAlignNames{gts::EnumName{UiVerticalAlign::Top, "Top"},
                                                 gts::EnumName{UiVerticalAlign::Middle, "Middle"},
                                                 gts::EnumName{UiVerticalAlign::Bottom, "Bottom"}};

struct UiTextMeasurement
{
    float width     = 0.0f;
    float height    = 0.0f;
    int   lineCount = 0;

    bool operator==(const UiTextMeasurement&) const = default;
};

enum class UiDirtyFlags : uint8_t
{
    None      = 0,
    Structure = 1 << 0,
    Layout    = 1 << 1,
    Visual    = 1 << 2
};

UiDirtyFlags operator|(UiDirtyFlags lhs, UiDirtyFlags rhs);

UiDirtyFlags& operator|=(UiDirtyFlags& lhs, UiDirtyFlags rhs);

bool hasFlag(UiDirtyFlags value, UiDirtyFlags flag);
