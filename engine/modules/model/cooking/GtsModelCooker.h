#pragma once
#include <string>
#include <vector>
#include "Appearance.h"
#include "AssetCooker.h"
#include "ClothBinding.h"
struct GtsModelImportBundle;
namespace gts::rendering
{
    struct GtsModelCookerOptions : AssetCookerOptions
    {
        std::filesystem::path             baseColorTextureOverride;
        bool                              vertexColorOnly = false;
        std::string                       collisionNode;
        bool                              generateThumbnail = false;
        bool                              validateOnly      = false;
        std::vector<assets::ClothBinding> cloth;
        assets::AssetAppearances appearances;
    };
    class GtsModelCooker
    {
        public:
        static AssetCookResult cookModelBundle(const GtsModelImportBundle&  bundle,
                                               const std::filesystem::path& sourcePath,
                                               const GtsModelCookerOptions& options);

        static AssetCookResult cookSourceAsset(const std::filesystem::path& sourcePath,
                                               const GtsModelCookerOptions& options);
    };
} // namespace gts::rendering
