#include "GtsModelRequest.h"

bool GtsModelCapabilities::satisfies(const GtsModelCapabilities& required) const
{
    return (!required.geometry || geometry) && (!required.hierarchy || hierarchy) &&
           (!required.animationHierarchies || animationHierarchies) && (!required.skinBindings || skinBindings) &&
           (!required.animations || animations);
}
