#pragma once

#include <span>

#include "Entity.h"
struct GtsStaticVertex;
class ECSWorld;

namespace gts::rendering
{
    bool updateMeshBounds(ECSWorld& world, Entity entity, std::span<const GtsStaticVertex> vertices);
}
