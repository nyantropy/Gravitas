#pragma once

#include <optional>
#include <cstdint>

struct QueueFamilyIndices
{
    std::optional<uint32_t> graphicsFamily;
    std::optional<uint32_t> presentFamily;
    bool                    graphicsSupportsCompute = false;

    bool isComplete(bool requirePresentFamily = true) const;
};
