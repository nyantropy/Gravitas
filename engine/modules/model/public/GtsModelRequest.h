#pragma once

#include <filesystem>

struct GtsModelCapabilities
{
    bool geometry     = false;
    bool hierarchy    = false;
    bool animationHierarchies = false;
    bool skinBindings = false;
    bool animations   = false;

    bool satisfies(const GtsModelCapabilities& required) const;
};

struct GtsModelRequest
{
    std::filesystem::path path;
    GtsModelCapabilities  requiredCapabilities;
};
