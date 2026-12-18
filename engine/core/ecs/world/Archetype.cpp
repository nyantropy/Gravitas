#include "Archetype.h"

bool EntityLocation::isAssigned() const
{
    return archetypeIndex != InvalidIndex && rowIndex != InvalidIndex;
}
