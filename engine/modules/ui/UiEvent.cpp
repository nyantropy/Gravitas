#include "UiEvent.h"

void UiEvent::consume()

{
    consumed = true;
}

void UiEvent::preventDefault()

{
    defaultPrevented = true;
}
