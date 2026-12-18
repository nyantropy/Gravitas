#pragma once

#include <string_view>

#include "EcsSimulationContext.h"

// Pure deterministic system — runs at the fixed simulation tick rate.
// Suitable for physics, animation, and deterministic gameplay logic.
class ECSSimulationSystem
{
    public:
    virtual ~ECSSimulationSystem()                       = default;
    virtual void update(const EcsSimulationContext& ctx) = 0;

    std::string_view getName() const;

    void setDebugName(std::string_view name);

    private:
    std::string_view debugName = "ECSSimulationSystem";
};
