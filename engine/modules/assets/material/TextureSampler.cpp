#include "TextureSampler.h"

#include <cmath>

namespace gts::rendering
{
    bool TextureSamplerDesc::valid() const
    {
        const auto validFilter = [](TextureFilter filter)
        {
            return filter == TextureFilter::Nearest || filter == TextureFilter::Linear;
        };
        const auto validAddress = [](TextureAddressMode address)
        {
            return address == TextureAddressMode::Repeat || address == TextureAddressMode::ClampToEdge ||
                   address == TextureAddressMode::MirroredRepeat;
        };
        return validFilter(minFilter) && validFilter(magFilter) &&
               (mipmapMode == TextureMipmapMode::Disabled || mipmapMode == TextureMipmapMode::Nearest ||
                mipmapMode == TextureMipmapMode::Linear) &&
               validAddress(addressU) && validAddress(addressV) && validAddress(addressW) &&
               std::isfinite(maxAnisotropy) && maxAnisotropy >= 1.0f;
    }
} // namespace gts::rendering
