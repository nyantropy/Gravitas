#pragma once
#include "Water.h"
#include "GtsJsonValue.h"
namespace gts::scene
{
    Water readWater(const GtsJsonValue& node);
    void  writeWater(GtsJsonValue::Object& node, const Water& water);
} // namespace gts::scene
