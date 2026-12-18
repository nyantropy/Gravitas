#include "Timer.h"

Timer::Timer() : lastTime(std::chrono::high_resolution_clock::now()) {}

float Timer::tick()
{
    const auto                         currentTime = std::chrono::high_resolution_clock::now();
    const std::chrono::duration<float> delta       = currentTime - lastTime;
    lastTime                                       = currentTime;
    elapsedTime += delta.count();
    ++frameCount;
    return delta.count();
}

float Timer::getElapsedTime() const
{
    return elapsedTime;
}

uint64_t Timer::getFrameCount() const
{
    return frameCount;
}
