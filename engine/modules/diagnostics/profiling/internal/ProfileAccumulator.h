#pragma once
#include "GtsFrameStats.h"
class ProfileAccumulator
{
    public:
    void add(const GtsFrameStats& stats, float deltaSeconds);
    bool shouldPrint() const;
    void printProfile() const;
    void reset();

    private:
    float         elapsedSeconds = 0.0f;
    int           frameCount     = 0;
    GtsFrameStats sum{};
    // Timing/screenshot peaks and the latest ordinary counters follow the original reporting policy.
    GtsFrameStats max{};
};
