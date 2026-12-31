#include "TextureCooker.h"

#include <utility>

namespace gts::rendering
{
    bool TextureCookInput::decoded() const
    {
        return width > 0 && height > 0 && !rgba8Pixels.empty();
    }

    bool TextureCookResult::hasErrors() const
    {
        return hasAssetErrors(diagnostics);
    }

    bool TextureCookResult::succeeded() const
    {
        return !hasErrors();
    }

    namespace
    {
        void addDiagnostic(TextureCookResult&           result,
                           AssetDiagnosticSeverity      severity,
                           std::string                  code,
                           std::string                  message,
                           const std::filesystem::path& sourcePath)
        {
            result.diagnostics.push_back({severity, std::move(code), std::move(message), sourcePath, 0});
        }

    } // namespace

    TextureColorSpace colorSpaceForTextureCookRole(TextureCookRole role)
    {
        switch (role)
        {
        case TextureCookRole::BaseColor:
        case TextureCookRole::Emissive:
        case TextureCookRole::UiColor:
        case TextureCookRole::ParticleColor:
        case TextureCookRole::ToonRamp:
            return TextureColorSpace::SRgb;
        case TextureCookRole::MetallicRoughness:
        case TextureCookRole::Normal:
        case TextureCookRole::AmbientOcclusion:
        case TextureCookRole::FontAtlas:
        case TextureCookRole::Data:
            return TextureColorSpace::Linear;
        }
        return TextureColorSpace::SRgb;
    }

    const char* textureCookRoleName(TextureCookRole role)
    {
        switch (role)
        {
        case TextureCookRole::BaseColor:
            return "base-color";
        case TextureCookRole::MetallicRoughness:
            return "metallic-roughness";
        case TextureCookRole::Normal:
            return "normal";
        case TextureCookRole::AmbientOcclusion:
            return "ambient-occlusion";
        case TextureCookRole::Emissive:
            return "emissive";
        case TextureCookRole::UiColor:
            return "ui";
        case TextureCookRole::FontAtlas:
            return "font-atlas";
        case TextureCookRole::ParticleColor:
            return "particle";
        case TextureCookRole::ToonRamp:
            return "ramp";
        case TextureCookRole::Data:
            return "data";
        }
        return "base-color";
    }

    bool parseTextureCookRole(const std::string& value, TextureCookRole& role)
    {
        if (value == "ramp")
            role = TextureCookRole::ToonRamp;
        else if (value == "base-color" || value == "basecolor" || value == "srgb")
            role = TextureCookRole::BaseColor;
        else if (value == "metallic-roughness" || value == "metallicroughness")
            role = TextureCookRole::MetallicRoughness;
        else if (value == "normal")
            role = TextureCookRole::Normal;
        else if (value == "ambient-occlusion" || value == "ao")
            role = TextureCookRole::AmbientOcclusion;
        else if (value == "emissive")
            role = TextureCookRole::Emissive;
        else if (value == "ui")
            role = TextureCookRole::UiColor;
        else if (value == "font-atlas" || value == "font")
            role = TextureCookRole::FontAtlas;
        else if (value == "particle")
            role = TextureCookRole::ParticleColor;
        else if (value == "data" || value == "linear")
            role = TextureCookRole::Data;
        else
            return false;
        return true;
    }

    TextureSamplerDesc defaultSamplerForTextureCookRole(TextureCookRole role, bool generateMipmaps)
    {
        TextureSamplerDesc sampler;
        sampler.mipmapMode = generateMipmaps ? TextureMipmapMode::Linear : TextureMipmapMode::Nearest;
        if (role == TextureCookRole::ToonRamp)
        {
            sampler.addressU = sampler.addressV = sampler.addressW = TextureAddressMode::ClampToEdge;
        }
        else if (role == TextureCookRole::FontAtlas)
        {
            sampler.minFilter     = TextureFilter::Nearest;
            sampler.magFilter     = TextureFilter::Nearest;
            sampler.mipmapMode    = TextureMipmapMode::Nearest;
            sampler.addressU      = TextureAddressMode::ClampToEdge;
            sampler.addressV      = TextureAddressMode::ClampToEdge;
            sampler.addressW      = TextureAddressMode::ClampToEdge;
            sampler.maxAnisotropy = 1.0f;
        }
        return sampler;
    }

    TextureCookResult TextureCooker::cookTexture(const TextureCookInput&      imported,
                                                 AssetId                      assetId,
                                                 const TextureCookerOptions&  options,
                                                 const std::filesystem::path& diagnosticSource)
    {
        TextureCookResult           result;
        const std::filesystem::path sourcePath = diagnosticSource.empty() ? imported.sourcePath : diagnosticSource;

        if (!imported.decoded())
        {
            addDiagnostic(result,
                          AssetDiagnosticSeverity::Error,
                          "TEXTURE_DECODE_FAILED",
                          "Imported texture does not contain decoded RGBA8 pixels",
                          sourcePath);
            return result;
        }

        const uint64_t expectedBytes = static_cast<uint64_t>(imported.width) * imported.height * 4u;
        if (imported.width == 0 || imported.height == 0 || imported.rgba8Pixels.size() != expectedBytes)
        {
            addDiagnostic(result,
                          AssetDiagnosticSeverity::Error,
                          "TEXTURE_INVALID_DIMENSIONS",
                          "Imported texture dimensions or byte count are invalid",
                          sourcePath);
            return result;
        }

        const TextureColorSpace colorSpace = colorSpaceForTextureCookRole(options.role);
        result.texture.id                  = assetId;
        result.texture.debugName           = !options.debugName.empty() ? options.debugName : imported.debugName;
        result.texture.width               = imported.width;
        result.texture.height              = imported.height;
        result.texture.colorSpace          = colorSpace;
        result.texture.format =
            colorSpace == TextureColorSpace::SRgb ? TextureAssetFormat::RGBA8_SRgb : TextureAssetFormat::RGBA8_UNorm;
        result.texture.defaultSampler = options.sampler;

        std::vector<uint8_t> basePixels = imported.rgba8Pixels;
        if (options.role == TextureCookRole::FontAtlas && imported.sourceChannelCount == 1u)
        {
            for (size_t i = 0; i + 3u < basePixels.size(); i += 4u)
            {
                const uint8_t luminance = basePixels[i];
                basePixels[i]           = 255u;
                basePixels[i + 1u]      = 255u;
                basePixels[i + 2u]      = 255u;
                basePixels[i + 3u]      = luminance;
            }
        }

        result.texture.setRgba8Pixels(
            std::move(basePixels), options.generateMipmaps, options.role == TextureCookRole::Normal);
        if (!imported.sourcePath.empty())
            result.texture.dependencies.push_back(
                AssetReference::fromLogicalPath(imported.sourcePath.generic_string()));
        return result;
    }
} // namespace gts::rendering
