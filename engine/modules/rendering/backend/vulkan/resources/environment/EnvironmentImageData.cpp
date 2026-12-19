#include "EnvironmentImageData.h"
#include <algorithm>
#include <cmath>
#include "LightingMath.h"
#include "LightingFrameData.h"
#include "MaterialTypes.h"
namespace gts::vulkan
{
    namespace
    {
        constexpr uint32_t IrradiancePhiSamples   = 32;
        constexpr uint32_t IrradianceThetaSamples = 16;
        constexpr uint32_t PrefilterSampleCount   = 64;
        constexpr uint32_t BrdfSampleCount        = 128;
        glm::vec2          hammersley2d(uint32_t index, uint32_t count)
        {
            uint32_t bits = index;

            bits = (bits << 16u) | (bits >> 16u);
            bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
            bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
            bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
            bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
            return {static_cast<float>(index) / static_cast<float>(std::max(1u, count)),
                    static_cast<float>(bits) * 2.3283064365386963e-10f};
        }
        glm::vec3 importanceSampleGgx(const glm::vec2& xi, const glm::vec3& normal, float roughness)
        {
            const float alpha    = sanitizeMaterialRoughness(roughness);
            const float a        = alpha * alpha;
            const float phi      = 2.0f * gts::rendering::PbrPi * xi.x;
            const float cosTheta = std::sqrt(std::max(0.0f, (1.0f - xi.y) / (1.0f + (a * a - 1.0f) * xi.y)));
            const float sinTheta = std::sqrt(std::max(0.0f, 1.0f - cosTheta * cosTheta));

            const glm::vec3 halfway = {std::cos(phi) * sinTheta, std::sin(phi) * sinTheta, cosTheta};

            const glm::vec3 up =
                std::abs(normal.z) < 0.999f ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
            const glm::vec3 tangent = gts::rendering::safeLightingNormalize(glm::cross(up, normal), {1.0f, 0.0f, 0.0f});
            const glm::vec3 bitangent = glm::cross(normal, tangent);
            return gts::rendering::safeLightingNormalize(
                tangent * halfway.x + bitangent * halfway.y + normal * halfway.z, normal);
        }
        void appendTexel(std::vector<float>& data, const glm::vec3& rgb)
        {
            data.push_back(std::max(0.0f, rgb.x));
            data.push_back(std::max(0.0f, rgb.y));
            data.push_back(std::max(0.0f, rgb.z));
            data.push_back(1.0f);
        }
    } // namespace
    glm::vec3 HdrEquirectangularImage::sampleDirection(const glm::vec3& direction) const
    {
        if (width == 0 || height == 0 || pixels.empty())
            return {0.0f, 0.0f, 0.0f};

        const glm::vec2 uv = gts::rendering::equirectangularUvForDirection(direction);
        const float     x  = uv.x * static_cast<float>(width);
        const float     y  = std::clamp(uv.y, 0.0f, 1.0f) * static_cast<float>(height - 1u);
        const int       x0 = static_cast<int>(std::floor(x)) % static_cast<int>(width);
        const int       x1 = (x0 + 1) % static_cast<int>(width);
        const int       y0 = std::clamp(static_cast<int>(std::floor(y)), 0, static_cast<int>(height - 1u));
        const int       y1 = std::clamp(y0 + 1, 0, static_cast<int>(height - 1u));
        const float     tx = x - std::floor(x);
        const float     ty = y - std::floor(y);

        const auto at = [this](int px, int py)
        {
            return glm::vec3(pixels[static_cast<size_t>(py) * width + static_cast<size_t>(px)]);
        };
        const glm::vec3 a = glm::mix(at(x0, y0), at(x1, y0), tx);
        const glm::vec3 b = glm::mix(at(x0, y1), at(x1, y1), tx);
        return glm::max(glm::mix(a, b, ty), glm::vec3(0.0f));
    }
    std::vector<float> generateEnvironmentImageData(const HdrEquirectangularImage* source,
                                                    EnvironmentImageKind           kind,
                                                    uint32_t                       baseSize,
                                                    uint32_t                       mipLevels)
    {
        std::vector<float> data;
        if (kind == EnvironmentImageKind::BrdfLut)
        {
            data.reserve(static_cast<size_t>(baseSize) * baseSize * 4u);
            for (uint32_t y = 0; y < baseSize; ++y)
            {
                for (uint32_t x = 0; x < baseSize; ++x)
                {
                    const float nDotV     = (static_cast<float>(x) + 0.5f) / static_cast<float>(baseSize);
                    const float roughness = (static_cast<float>(y) + 0.5f) / static_cast<float>(baseSize);

                    const float     clampedNDotV     = gts::rendering::saturateLighting(nDotV);
                    const float     clampedRoughness = sanitizeMaterialRoughness(roughness);
                    const glm::vec3 view             = {
                        std::sqrt(std::max(0.0f, 1.0f - clampedNDotV * clampedNDotV)), 0.0f, clampedNDotV};
                    const glm::vec3 normal = {0.0f, 0.0f, 1.0f};

                    float scale = 0.0f;
                    float bias  = 0.0f;
                    for (uint32_t i = 0; i < BrdfSampleCount; ++i)
                    {
                        const glm::vec3 halfway =
                            importanceSampleGgx(hammersley2d(i, BrdfSampleCount), normal, clampedRoughness);
                        const glm::vec3 light = gts::rendering::safeLightingNormalize(
                            2.0f * glm::dot(view, halfway) * halfway - view, normal);

                        const float nDotL = gts::rendering::saturateLighting(light.z);
                        const float nDotH = gts::rendering::saturateLighting(halfway.z);
                        const float vDotH = gts::rendering::saturateLighting(glm::dot(view, halfway));
                        if (nDotL <= 0.0f || nDotH <= 0.0f)
                            continue;

                        const float geometry = gts::rendering::geometrySmith(clampedNDotV, nDotL, clampedRoughness);
                        const float visibility =
                            (geometry * vDotH) / std::max(nDotH * clampedNDotV, gts::rendering::PbrEpsilon);
                        const float fresnel = std::pow(1.0f - vDotH, 5.0f);
                        scale += (1.0f - fresnel) * visibility;
                        bias += fresnel * visibility;
                    }

                    const float     invSamples = 1.0f / static_cast<float>(BrdfSampleCount);
                    const glm::vec2 integrated{scale * invSamples, bias * invSamples};
                    data.push_back(std::max(0.0f, integrated.x));
                    data.push_back(std::max(0.0f, integrated.y));
                    data.push_back(0.0f);
                    data.push_back(1.0f);
                }
            }
            return data;
        }
        size_t texelCount = 0;
        for (uint32_t mip = 0; mip < mipLevels; ++mip)
        {
            const uint32_t size = std::max(1u, baseSize >> mip);
            texelCount += static_cast<size_t>(size) * size * gts::rendering::EnvironmentCubemapFaceCount;
        }
        data.reserve(texelCount * 4u);
        for (uint32_t mip = 0; mip < mipLevels; ++mip)
        {
            const uint32_t size   = std::max(1u, baseSize >> mip);
            const float roughness = mipLevels > 1 ? static_cast<float>(mip) / static_cast<float>(mipLevels - 1u) : 0.0f;
            for (uint32_t face = 0; face < gts::rendering::EnvironmentCubemapFaceCount; ++face)
            {
                for (uint32_t y = 0; y < size; ++y)
                {
                    for (uint32_t x = 0; x < size; ++x)
                    {
                        if (source == nullptr)
                        {
                            appendTexel(data, {0.0f, 0.0f, 0.0f});
                            continue;
                        }
                        switch (kind)
                        {
                        case EnvironmentImageKind::Radiance:
                        {
                            const glm::vec3 direction = gts::rendering::cubemapDirectionForFaceUv(
                                static_cast<gts::rendering::EnvironmentCubemapFace>(face),
                                (static_cast<float>(x) + 0.5f) / static_cast<float>(size),
                                (static_cast<float>(y) + 0.5f) / static_cast<float>(size));
                            appendTexel(data, source->sampleDirection(direction));
                            break;
                        }
                        case EnvironmentImageKind::Irradiance:
                        {
                            const glm::vec3 normal = gts::rendering::cubemapDirectionForFaceUv(
                                static_cast<gts::rendering::EnvironmentCubemapFace>(face),
                                (static_cast<float>(x) + 0.5f) / static_cast<float>(size),
                                (static_cast<float>(y) + 0.5f) / static_cast<float>(size));
                            const glm::vec3 up =
                                std::abs(normal.y) < 0.999f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(0.0f, 0.0f, 1.0f);
                            const glm::vec3 right =
                                gts::rendering::safeLightingNormalize(glm::cross(up, normal), {1.0f, 0.0f, 0.0f});
                            const glm::vec3 tangentUp = glm::cross(normal, right);

                            glm::vec3 irradiance{0.0f};
                            for (uint32_t phiIndex = 0; phiIndex < IrradiancePhiSamples; ++phiIndex)
                            {
                                const float phi = 2.0f * gts::rendering::PbrPi * (static_cast<float>(phiIndex) + 0.5f) /
                                                  static_cast<float>(IrradiancePhiSamples);
                                for (uint32_t thetaIndex = 0; thetaIndex < IrradianceThetaSamples; ++thetaIndex)
                                {
                                    const float     theta           = 0.5f * gts::rendering::PbrPi *
                                                                      (static_cast<float>(thetaIndex) + 0.5f) /
                                                                      static_cast<float>(IrradianceThetaSamples);
                                    const float     sinTheta        = std::sin(theta);
                                    const float     cosTheta        = std::cos(theta);
                                    const glm::vec3 sampleDirection = right * (std::cos(phi) * sinTheta) +
                                                                      tangentUp * (std::sin(phi) * sinTheta) +
                                                                      normal * cosTheta;
                                    irradiance += source->sampleDirection(sampleDirection) * cosTheta * sinTheta;
                                }
                            }

                            const float sampleCount = static_cast<float>(IrradiancePhiSamples * IrradianceThetaSamples);
                            appendTexel(data, irradiance * (gts::rendering::PbrPi / sampleCount));
                            break;
                        }
                        case EnvironmentImageKind::PrefilteredSpecular:
                        {
                            const glm::vec3 reflection = gts::rendering::cubemapDirectionForFaceUv(
                                static_cast<gts::rendering::EnvironmentCubemapFace>(face),
                                (static_cast<float>(x) + 0.5f) / static_cast<float>(size),
                                (static_cast<float>(y) + 0.5f) / static_cast<float>(size));
                            const glm::vec3 view = reflection;
                            glm::vec3       color{0.0f};
                            float           totalWeight = 0.0f;
                            for (uint32_t i = 0; i < PrefilterSampleCount; ++i)
                            {
                                const glm::vec3 halfway =
                                    importanceSampleGgx(hammersley2d(i, PrefilterSampleCount), reflection, roughness);
                                const glm::vec3 light = gts::rendering::safeLightingNormalize(
                                    2.0f * glm::dot(view, halfway) * halfway - view, reflection);
                                const float nDotL = gts::rendering::saturateLighting(glm::dot(reflection, light));
                                if (nDotL <= 0.0f)
                                    continue;

                                color += source->sampleDirection(light) * nDotL;
                                totalWeight += nDotL;
                            }
                            appendTexel(data,
                                        totalWeight > 0.0f ? color / totalWeight : source->sampleDirection(reflection));
                            break;
                        }
                        case EnvironmentImageKind::BrdfLut:
                            break;
                        }
                    }
                }
            }
        }
        return data;
    }
} // namespace gts::vulkan
