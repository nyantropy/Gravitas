#pragma once
#include <string>
#include <vector>
#include "AssetCooker.h"
#include "ClothBinding.h"
#include "ModelAssetTypes.h"
struct GtsModelAsset;
struct GtsModelImportBundle;
namespace gts::rendering
{
    struct GtsModelCookerOptions : AssetCookerOptions
    {
        std::filesystem::path baseColorTextureOverride;
        bool                  vertexColorOnly = false;
        std::string           collisionNode;
        bool                  validateOnly = false;
        std::vector<assets::ClothBinding> cloth;
    };
    struct GtsModelCookResult : AssetCookResult
    {
        std::vector<ModelAssetData> models;
    };
    class GtsModelCooker
    {
        public:
        static GtsModelCookResult cookModelBundle(const GtsModelImportBundle&  bundle,
                                                  const std::filesystem::path& sourcePath,
                                                  const GtsModelCookerOptions& options);

        static GtsModelCookResult cookModelAsset(const GtsModelAsset&         model,
                                                 const std::filesystem::path& sourcePath,
                                                 const GtsModelCookerOptions& options);

        static GtsModelCookResult cookSourceAsset(const std::filesystem::path& sourcePath,
                                                  const GtsModelCookerOptions& options);
    };
} // namespace gts::rendering
