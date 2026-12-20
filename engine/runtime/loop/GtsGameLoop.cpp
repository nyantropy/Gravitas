#include "GtsGameLoop.h"
#include "SimulationSettings.h"
#include <stdexcept>

GtsGameLoop::GtsGameLoop(const SimulationSettings& settings)
{
    if (settings.tickRate <= 0)
        throw std::invalid_argument("Simulation tick rate must be positive");
    fixedTimestep = 1.0f / static_cast<float>(settings.tickRate);
    accumulator   = 0.0f;
    paused        = false;
}

int GtsGameLoop::advance(float realDt)
{
    if (paused)
        return 0;
    accumulator += realDt;
    int ticks = 0;
    while (accumulator >= fixedTimestep)
    {
        accumulator -= fixedTimestep;
        ++ticks;
    }
    return ticks;
}

float GtsGameLoop::alpha() const
{
    return accumulator / fixedTimestep;
}

float GtsGameLoop::simulationDt() const
{
    return paused ? 0.0f : fixedTimestep;
}
