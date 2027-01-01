#pragma once

#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "ResourceTypes.h"
#include "UiHandle.h"
#include "UiLayout.h"
#include "UiStyle.h"
#include "UiTypes.h"

struct UiVerticalScroll
{
    static constexpr float indicatorWidthPixels = 4.0f;

    float    contentHeight  = 0.0f;
    float    pendingPixels  = 0.0f;
    UiHandle revealTarget   = UI_INVALID_HANDLE;
    UiColor  indicatorColor = {0, 0, 0, 0};

    bool operator==(const UiVerticalScroll&) const = default;
};

struct UiContainerData
{
    std::optional<UiVerticalScroll> verticalScroll;

    bool operator==(const UiContainerData&) const = default;
};

struct UiRectData
{
    UiColor color           = {1.0f, 1.0f, 1.0f, 1.0f};
    UiColor borderColor     = {0.0f, 0.0f, 0.0f, 0.0f};
    UiColor shadowColor     = {0.0f, 0.0f, 0.0f, 0.0f};
    UiVec2  shadowOffset    = {0.0f, 0.0f};
    float   borderThickness = 0.0f;
    float   cornerRadius    = 0.0f;
    float   shadowBlur      = 0.0f;
    bool    usePixelMetrics = false;

    bool operator==(const UiRectData&) const = default;
};

enum class TextureColorSpace;

struct UiImageData
{
    std::string                      imageAsset;
    texture_id_type                  textureID   = 0;
    UiColor                          tint        = {1.0f, 1.0f, 1.0f, 1.0f};
    float                            imageAspect = 1.0f;
    float                            rotation    = 0.0f;
    bool                             fitInside   = false;
    std::optional<TextureColorSpace> colorSpace{};

    bool operator==(const UiImageData&) const = default;
};

struct UiNineSliceData
{
    std::string imageAsset;
    UiColor     tint = {1.0f, 1.0f, 1.0f, 1.0f};
    UiThickness slice;

    bool operator==(const UiNineSliceData&) const = default;
};

struct UiTextData
{
    std::string       text;
    std::string       fontAsset;
    UiColor           color           = {1.0f, 1.0f, 1.0f, 1.0f};
    float             scale           = 1.0f;
    UiTextWrapMode    wrapMode        = UiTextWrapMode::None;
    UiHorizontalAlign horizontalAlign = UiHorizontalAlign::Left;
    UiVerticalAlign   verticalAlign   = UiVerticalAlign::Top;
    int               maxLines        = 0;
    float             lineHeight      = 1.0f;
    float             letterSpacing   = 0.0f;
    float             fontSizePixels  = 0.0f;

    bool operator==(const UiTextData&) const = default;
};

struct UiLineData
{
    UiVec2  start     = {0.0f, 0.0f};
    UiVec2  end       = {1.0f, 1.0f};
    UiColor color     = {1.0f, 1.0f, 1.0f, 1.0f};
    float   thickness = 0.002f;

    bool operator==(const UiLineData&) const = default;
};

struct UiCircleData
{
    UiColor        color     = {1.0f, 1.0f, 1.0f, 1.0f};
    int            segments  = 32;
    bool           fitInside = false;
    UiCircleStroke stroke{};

    bool operator==(const UiCircleData&) const = default;
};

struct UiGridCellData
{
    UiColor color   = {0.0f, 0.0f, 0.0f, 1.0f};
    bool    visible = true;

    bool operator==(const UiGridCellData&) const = default;
};

struct UiGridData
{
    int                         columns = 0;
    int                         rows    = 0;
    std::vector<UiGridCellData> cells;
    UiColor                     hiddenColor = {0.0f, 0.0f, 0.0f, 1.0f};
    float                       cellInset   = 0.0f;

    bool operator==(const UiGridData&) const = default;

    const UiGridCellData* cellAt(int x, int y) const;
};

using UiNodePayload = std::variant<UiContainerData,
                                   UiRectData,
                                   UiImageData,
                                   UiNineSliceData,
                                   UiTextData,
                                   UiGridData,
                                   UiLineData,
                                   UiCircleData>;

struct UiNode
{
    UiHandle              handle = UI_INVALID_HANDLE;
    UiNodeType            type   = UiNodeType::Container;
    UiHandle              parent = UI_INVALID_HANDLE;
    std::vector<UiHandle> children;

    UiLayoutSpec     layout;
    UiComputedLayout computedLayout;
    UiStyle          style;
    UiStateFlags     state;
    UiNodePayload    payload = UiContainerData{};

    bool isVisible() const;
};
