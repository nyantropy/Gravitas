#pragma once

#include <compare>
#include <cstdint>

namespace gts::rendering
{
    enum class TextureFilter : uint16_t
    {
        Nearest = 1,
        Linear  = 2
    };

    enum class TextureMipmapMode : uint16_t
    {
        Disabled = 0,
        Nearest  = 1,
        Linear   = 2
    };

    enum class TextureAddressMode : uint16_t
    {
        Repeat         = 1,
        ClampToEdge    = 2,
        MirroredRepeat = 3
    };

    struct TextureSamplerDesc
    {
        TextureFilter      minFilter     = TextureFilter::Linear;
        TextureFilter      magFilter     = TextureFilter::Linear;
        TextureMipmapMode  mipmapMode    = TextureMipmapMode::Linear;
        TextureAddressMode addressU      = TextureAddressMode::Repeat;
        TextureAddressMode addressV      = TextureAddressMode::Repeat;
        TextureAddressMode addressW      = TextureAddressMode::Repeat;
        float              maxAnisotropy = 1.0f;

        auto operator<=>(const TextureSamplerDesc&) const = default;
        bool valid() const;
    };
} // namespace gts::rendering
