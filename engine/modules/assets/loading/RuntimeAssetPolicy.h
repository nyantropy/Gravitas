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

    bool isCookedMeshAssetPath(const std::filesystem::path& path);

    bool isCookedTextureAssetPath(const std::filesystem::path& path);

    bool isRuntimeSourceMeshAssetPath(const std::filesystem::path& path);

    bool isRuntimeSourceTextureAssetPath(const std::filesystem::path& path);

    bool runtimeSourceMeshFallbackSupported(const std::filesystem::path& path);

    bool runtimeSourceTextureFallbackSupported(const std::filesystem::path& path);

    std::filesystem::path expectedCookedMeshAssetPath(const std::filesystem::path& sourcePath);

    std::filesystem::path expectedCookedTextureAssetPath(const std::filesystem::path& sourcePath);

    std::filesystem::path expectedCookedModelAssetPath(const std::filesystem::path& sourcePath);

    RuntimeSourceAssetPolicy runtimeSourceAssetPolicy();

    bool runtimeSourceAssetFallbackAllowed();
} // namespace gts::assets
