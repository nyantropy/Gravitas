#include "UiGridGeometry.h"

#include <algorithm>
#include <cmath>

#include "UiNode.h"

UiGridGeometry::UiGridGeometry(const UiNode& grid)
    : content(grid.computedLayout.contentRect), clip(grid.computedLayout.clipRect),
      columns(std::max(1, grid.layout.gridColumns)), rows(std::max(1, grid.layout.gridRows)),
      columnGap(grid.layout.gridColumnGap), rowGap(grid.layout.gridRowGap),
      cellWidth(std::max(0.0f, (content.width - columnGap * (columns - 1)) / columns)),
      cellHeight(std::max(0.0f, (content.height - rowGap * (rows - 1)) / rows))
{
}

std::optional<UiGridCell> UiGridGeometry::cellAt(float x, float y) const
{
    if (!std::isfinite(x) || !std::isfinite(y) || x < clip.x || x >= clip.x + clip.width || y < clip.y ||
        y >= clip.y + clip.height || x < content.x || x >= content.x + content.width || y < content.y ||
        y >= content.y + content.height || cellWidth <= 0 || cellHeight <= 0 || cellWidth + columnGap <= 0 ||
        cellHeight + rowGap <= 0)
        return std::nullopt;

    const int column =
        static_cast<int>(std::min((x - content.x) / (cellWidth + columnGap), static_cast<float>(columns - 1)));
    const int row = static_cast<int>(std::min((y - content.y) / (cellHeight + rowGap), static_cast<float>(rows - 1)));
    const UiRect cell = slot(column, row);
    if ((columnGap > 0 && x >= cell.x + cell.width) || (rowGap > 0 && y >= cell.y + cell.height))
        return std::nullopt;
    return UiGridCell{column, row};
}

UiRect UiGridGeometry::slot(int column, int row, int columnSpan, int rowSpan) const
{
    return {content.x + column * (cellWidth + columnGap),
            content.y + row * (cellHeight + rowGap),
            cellWidth * columnSpan + columnGap * (columnSpan - 1),
            cellHeight * rowSpan + rowGap * (rowSpan - 1)};
}
