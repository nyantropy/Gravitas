#include "UiNode.h"

#include <cstddef>

const UiGridCellData* UiGridData::cellAt(int x, int y) const
{
    if (x < 0 || y < 0 || x >= columns || y >= rows)
        return nullptr;
    const std::size_t index = static_cast<std::size_t>(y * columns + x);
    if (index >= cells.size())
        return nullptr;
    return &cells[index];
}

bool UiNode::isVisible() const
{
    return state.visible;
}
