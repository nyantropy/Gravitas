#pragma once

#include <cstdint>
#include <memory>

struct GtsRealizedModel;

// Non-owning logical association scoped to one shared realization. Obtain through materialSlot().
class GtsModelMaterialSlot
{
    public:
    GtsModelMaterialSlot() = default;

    private:
    friend class GtsModelInstance;
    std::weak_ptr<const GtsRealizedModel> owner;
    uint32_t                              geometryIndex  = 0;
    uint32_t                              primitiveIndex = 0;
};
