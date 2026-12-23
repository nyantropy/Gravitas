#include "AssetTypes.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace gts::rendering
{
    namespace
    {
        TextureMipData makeMip(uint32_t width, uint32_t height, std::vector<uint8_t> bytes)
        {
            TextureMipData mip;
            mip.width      = width;
            mip.height     = height;
            mip.rowPitch   = width * 4u;
            mip.slicePitch = mip.rowPitch * height;
            mip.bytes      = std::move(bytes);
            return mip;
        }
    } // namespace

    void TextureAssetData::setRgba8Pixels(std::vector<uint8_t> basePixels, bool generateMipmaps, bool normalMap)
    {
        if (!width || !height || uint64_t(width) * height > UINT32_MAX / 4u || basePixels.size() != width * height * 4u)
            throw std::invalid_argument("Invalid RGBA8 texture dimensions or byte count");
        mips.clear();
        mips.push_back(makeMip(width, height, std::move(basePixels)));
        if (generateMipmaps && defaultSampler.mipmapMode != TextureMipmapMode::Disabled)
        {
            while (mips.back().width > 1u || mips.back().height > 1u)
            {
                const TextureMipData& previous   = mips.back();
                const uint32_t        nextWidth  = std::max(1u, previous.width / 2u);
                const uint32_t        nextHeight = std::max(1u, previous.height / 2u);
                std::vector<uint8_t>  nextBytes(static_cast<size_t>(nextWidth) * nextHeight * 4u);
                for (uint32_t y = 0; y < nextHeight; ++y)
                {
                    for (uint32_t x = 0; x < nextWidth; ++x)
                    {
                        uint32_t  sums[4] = {};
                        uint32_t  count   = 0;
                        glm::vec3 normalSum(0.0f);
                        for (uint32_t oy = 0; oy < 2u; ++oy)
                        {
                            const uint32_t sy = std::min(previous.height - 1u, y * 2u + oy);
                            for (uint32_t ox = 0; ox < 2u; ++ox)
                            {
                                const uint32_t sx          = std::min(previous.width - 1u, x * 2u + ox);
                                const size_t   sourceIndex = (static_cast<size_t>(sy) * previous.width + sx) * 4u;
                                for (uint32_t channel = 0; channel < 4u; ++channel)
                                    sums[channel] += previous.bytes[sourceIndex + channel];
                                if (normalMap)
                                    normalSum += glm::vec3(previous.bytes[sourceIndex] / 127.5f - 1.0f,
                                                           previous.bytes[sourceIndex + 1u] / 127.5f - 1.0f,
                                                           previous.bytes[sourceIndex + 2u] / 127.5f - 1.0f);
                                ++count;
                            }
                        }
                        const size_t destinationIndex = (static_cast<size_t>(y) * nextWidth + x) * 4u;
                        for (uint32_t channel = 0; channel < 4u; ++channel)
                            nextBytes[destinationIndex + channel] =
                                static_cast<uint8_t>((sums[channel] + count / 2u) / count);
                        if (normalMap)
                        {
                            glm::vec3 normal = glm::length(normalSum) > 0.00001f ? glm::normalize(normalSum)
                                                                                 : glm::vec3(0.0f, 0.0f, 1.0f);
                            normal = glm::clamp(normal * 0.5f + glm::vec3(0.5f), glm::vec3(0.0f), glm::vec3(1.0f));
                            nextBytes[destinationIndex]      = static_cast<uint8_t>(std::round(normal.x * 255.0f));
                            nextBytes[destinationIndex + 1u] = static_cast<uint8_t>(std::round(normal.y * 255.0f));
                            nextBytes[destinationIndex + 2u] = static_cast<uint8_t>(std::round(normal.z * 255.0f));
                        }
                    }
                }
                mips.push_back(makeMip(nextWidth, nextHeight, std::move(nextBytes)));
            }
        }

        mipCount = static_cast<uint32_t>(mips.size());
    }

    AssetId stableAssetIdFromLogicalPath(std::string_view logicalPath)
    {
        uint64_t hash = 14695981039346656037ull;
        for (char ch : logicalPath)
        {
            hash ^= static_cast<unsigned char>(ch);
            hash *= 1099511628211ull;
        }
        return hash == InvalidAssetId ? 1ull : hash;
    }

    bool AssetReference::empty() const
    {
        return id == InvalidAssetId && logicalPath.empty();
    }

    AssetReference AssetReference::fromLogicalPath(std::string path)
    {
        AssetReference reference;
        reference.logicalPath = std::move(path);
        reference.id =
            reference.logicalPath.empty() ? InvalidAssetId : stableAssetIdFromLogicalPath(reference.logicalPath);
        return reference;
    }
    bool hasAssetErrors(std::span<const AssetDiagnostic> diagnostics)
    {
        return std::any_of(diagnostics.begin(),
                           diagnostics.end(),
                           [](const AssetDiagnostic& diagnostic)
                           {
                               return diagnostic.severity == AssetDiagnosticSeverity::Error;
                           });
    }
} // namespace gts::rendering
