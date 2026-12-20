#pragma once

#include <optional>

#include "UiTypes.h"

struct UiNode;

struct UiGridCell
{
    int column;
    int row;
};

class UiGridGeometry
{
    public:
    explicit UiGridGeometry(const UiNode& grid);
    std::optional<UiGridCell> cellAt(float x, float y) const;
    UiRect                    slot(int column, int row, int columnSpan = 1, int rowSpan = 1) const;

    private:
    UiRect content;
    UiRect clip;
    int    columns;
    int    rows;
    float  columnGap;
    float  rowGap;
    float  cellWidth;
    float  cellHeight;
};
