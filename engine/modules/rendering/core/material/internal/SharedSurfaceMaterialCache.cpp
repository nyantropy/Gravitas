#include "SharedSurfaceMaterialCache.h"

#include <functional>

namespace gts::rendering
{
    std::size_t SurfaceMaterialDescriptorHash::operator()(const SurfaceMaterialDescriptor& descriptor) const noexcept
    {
        std::size_t seed = std::hash<std::string>{}(descriptor.texturePath);
        combine(seed, std::hash<float>{}(descriptor.baseColor.r));
        combine(seed, std::hash<float>{}(descriptor.baseColor.g));
        combine(seed, std::hash<float>{}(descriptor.baseColor.b));
        combine(seed, std::hash<float>{}(descriptor.baseColor.a));
        combine(seed, std::hash<uint32_t>{}(static_cast<uint32_t>(descriptor.blendMode)));
        combine(seed, std::hash<bool>{}(descriptor.doubleSided));
        combine(seed, std::hash<bool>{}(descriptor.vertexColorOnly));
        combine(seed, std::hash<bool>{}(descriptor.depthWrite));
        combine(seed, std::hash<MaterialShaderFamily>{}(descriptor.shaderFamily));
        if (descriptor.shaderFamily == MaterialShaderFamily::Water)
        {
            const auto& water = descriptor.water;
            for (float value : {water.flowVelocity.x,
                                water.flowVelocity.y,
                                water.displacement,
                                water.turbulence,
                                water.deepColor.r,
                                water.deepColor.g,
                                water.deepColor.b,
                                water.absorption,
                                water.refraction,
                                water.foam})
                combine(seed, std::hash<float>{}(value));
        }
        return seed;
    }
    void SurfaceMaterialDescriptorHash::combine(std::size_t& seed, std::size_t value) noexcept
    {
        seed ^= value + 0x9e3779b97f4a7c15ull + (seed << 6u) + (seed >> 2u);
    }

} // namespace gts::rendering
