#pragma once

#include <map>
#include "GtsModelRealization.h"

// Main-thread service. Retains successful derived geometry and warnings until shutdown.
class GtsModelRealizationCache
{
    public:
    GtsModelRealizationResult realize(const GtsModelHandle& model);

    private:
    std::map<GtsModelHandle, GtsModelRealizationResult, std::owner_less<GtsModelHandle>> entries;
};
