#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "Appearance.h"
#include "ClothBinding.h"
#include "ColliderShape.h"
#include "GlmConfig.h"

namespace gts::assets
{
    enum class AssetMaterialMode
    {
        UnlitTextureOverride,
        CookedMeshMaterials,
        UnlitMeshMaterials
    };

    struct AssetPreviewSettings
    {
        float cameraDistance = 0.0f;

        bool operator==(const AssetPreviewSettings&) const = default;
    };

    struct AssetManifestBounds
    {
        glm::vec3 min{-0.5f};
        glm::vec3 max{0.5f};

        AssetManifestBounds transformed(const glm::mat4& matrix) const;
        bool operator==(const AssetManifestBounds&) const = default;
    };

    struct AssetManifest
    {
        int                                 version = 4;
        std::string                         id;
        std::string                         displayName;
        std::string                         sourceModelPath;
        std::string                         baseColorTexturePath;
        AssetMaterialMode                   materialMode = AssetMaterialMode::CookedMeshMaterials;
        glm::vec3                           scale        = {1.0f, 1.0f, 1.0f};
        AssetManifestBounds                 bounds;
        bool                                baseAtGround = true;
        AssetPreviewSettings                preview;
        std::vector<physics::ColliderShape> colliders;
        std::string                         collisionNode;
        std::vector<ClothBinding>           cloth;

        AssetAppearances appearances;

        std::string runtimeModelPath() const;

        bool operator==(const AssetManifest&) const = default;
    };

    bool          loadAssetManifest(const std::string& path, AssetManifest& manifest, std::string* error = nullptr);
    AssetManifest loadAssetManifestOrThrow(const std::string& path);
    AssetManifest saveAssetEdits(const std::filesystem::path&            path,
                                 std::span<const physics::ColliderShape> shapes,
                                 const AssetAppearances&                 appearances,
                                 std::span<const AppearancePart>         parts,
                                 const AssetManifest&                    expected);
    AssetManifest saveAssetColliders(const std::filesystem::path&            path,
                                     std::span<const physics::ColliderShape> shapes,
                                     const AssetManifest*                    expected = nullptr);
} // namespace gts::assets
