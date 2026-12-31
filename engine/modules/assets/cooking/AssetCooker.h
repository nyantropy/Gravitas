#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "AssetTypes.h"

namespace gts::rendering
{
    enum class CookedAssetOutputType
    {
        Mesh,
        Material,
        Model,
        Texture,
        TextureDependency
    };

    struct CookedAssetOutput
    {
        CookedAssetOutputType type = CookedAssetOutputType::Mesh;
        std::filesystem::path path;
        AssetReference        reference;
    };

    struct AssetCookerOptions
    {
        std::filesystem::path outputDirectory;
        std::string           explicitImporter;
        TextureCookRole       textureRole            = TextureCookRole::BaseColor;
        bool                  generateTextureMipmaps = true;
    };

    struct AssetCookResult
    {
        std::vector<MeshAssetData>     meshes;
        std::vector<MaterialAssetData> materials;
        std::vector<TextureAssetData>  textures;
        std::vector<CookedAssetOutput> outputs;
        std::vector<AssetDiagnostic>   diagnostics;
        AssetBounds                    visualBounds;

        bool hasErrors() const;

        bool succeeded() const;
    };

    class AssetCooker
    {
        public:
        static AssetCookResult cookSourceAsset(const std::filesystem::path& sourcePath,
                                               const AssetCookerOptions&    options);
    };
} // namespace gts::rendering
