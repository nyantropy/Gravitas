#pragma once

struct SimulationSettings;

// Fixed-timestep accumulator for the engine game loop.
// Owned by GravitasEngine; no heap allocations.
struct GtsGameLoop
{
    public:
    bool paused = false;

    // Initialise from config. Call once before the loop starts.
    explicit GtsGameLoop(const SimulationSettings& settings);

    // Advance the accumulator by realDt. Returns the number of simulation
    // ticks that should fire this frame (0 or more).
    int advance(float realDt);

    // The fractional remainder as a 0..1 alpha for render interpolation.
    float alpha() const;

    // Compute the deltaTime value exposed to simulation systems.
    // Returns fixedTimestep when running, 0.0f when paused.
    float simulationDt() const;

    private:
    float fixedTimestep = 1.0f / 20.0f; // derived from SimulationSettings::tickRate
    float accumulator   = 0.0f;
};
