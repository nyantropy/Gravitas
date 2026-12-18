#pragma once

#include <chrono>
#include <cstdint>

// a simple timer class designed to keep track of delta time throughout the engine
class Timer
{
    public:
    Timer();

    // designed to be called once per frame
    float tick();

    float    getElapsedTime() const;
    uint64_t getFrameCount() const;

    private:
    std::chrono::high_resolution_clock::time_point lastTime;
    float                                          elapsedTime = 0.0f;
    uint64_t                                       frameCount  = 0;
};
