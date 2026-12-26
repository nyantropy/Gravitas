#pragma once

#include <vector>

#include "ColliderShape.h"

struct ColliderComponent
{
    std::vector<gts::physics::ColliderShape> shapes;
};
