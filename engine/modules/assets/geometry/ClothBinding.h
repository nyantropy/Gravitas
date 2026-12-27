#pragma once

#include <string>

namespace gts::assets
{
    struct ClothBinding
    {
        std::string simulationNode;
        std::string garmentNode;

        bool operator==(const ClothBinding&) const = default;
    };
} // namespace gts::assets
