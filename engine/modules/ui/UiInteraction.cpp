#include "UiInteraction.h"

bool UiInputFrame::hasNavigationMove() const
{
    return navigationUpPressed || navigationDownPressed || navigationLeftPressed || navigationRightPressed ||
           navigationNextPressed || navigationPreviousPressed;
}

bool UiInputFrame::hasNavigationRequest() const
{
    return hasNavigationMove() || navigationSubmitPressed || cancelPressed;
}

UiNavigationDirection UiInputFrame::navigationDirection() const
{
    if (navigationNextPressed)
        return UiNavigationDirection::Next;
    if (navigationPreviousPressed)
        return UiNavigationDirection::Previous;
    if (navigationUpPressed)
        return UiNavigationDirection::Up;
    if (navigationDownPressed)
        return UiNavigationDirection::Down;
    if (navigationLeftPressed)
        return UiNavigationDirection::Left;
    if (navigationRightPressed)
        return UiNavigationDirection::Right;
    return UiNavigationDirection::None;
}
