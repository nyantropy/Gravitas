#pragma once

#include <filesystem>
#include <string>

namespace gts::assets
{
    enum class RuntimeSourceAssetPolicy
    {
        DevelopmentFallback,
        CookedOnly
    };

    std::string cookedAssetName(std::string name, std::string fallback);

    bool isCookedMeshAssetPath(const std::filesystem::path& path);

    bool isCookedTextureAssetPath(const std::filesystem::path& path);

    bool isRuntimeSourceMeshAssetPath(const std::filesystem::path& path);

    bool isRuntimeSourceTextureAssetPath(const std::filesystem::path& path);

    bool runtimeSourceMeshFallbackSupported(const std::filesystem::path& path);

    bool runtimeSourceTextureFallbackSupported(const std::filesystem::path& path);

    std::filesystem::path expectedCookedMeshAssetPath(const std::filesystem::path& sourcePath);

    std::filesystem::path expectedCookedCollisionAssetPath(const std::filesystem::path& sourcePath);

    std::filesystem::path expectedCookedTextureAssetPath(const std::filesystem::path& sourcePath);

    std::filesystem::path materialProduct(const std::filesystem::path& resources, const std::string& id);

    std::filesystem::path expectedCookedThumbnailPath(const std::filesystem::path& sourcePath);

    std::filesystem::path expectedCookedModelAssetPath(const std::filesystem::path& sourcePath);

    RuntimeSourceAssetPolicy runtimeSourceAssetPolicy();

    bool runtimeSourceAssetFallbackAllowed();
} // namespace gts::assets
