#pragma once

#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "AssetCooker.h"
#include "TextureCooker.h"

namespace gts::rendering::cooking_detail
{
    void                  addCookDiagnostic(AssetCookResult&             result,
                                            AssetDiagnosticSeverity      severity,
                                            std::string                  code,
                                            std::string                  message,
                                            const std::filesystem::path& sourcePath);
    std::filesystem::path outputDirectoryFor(const std::filesystem::path& sourcePath,
                                             const AssetCookerOptions&    options);
    AssetReference        referenceForCookedOutput(const std::filesystem::path& path);
    void                  addUniqueReference(std::vector<AssetReference>& references, const AssetReference& reference);
    TextureCookRole       cookRoleForMaterialRole(MaterialTextureRole role);
    const char*           materialRoleSuffix(MaterialTextureRole role);
    std::string           textureOutputStemFor(const TextureCookInput& texture, const std::string& fallback);
    TextureCookInput      textureInputForPath(const std::filesystem::path& path);
    void                  addMaterialTextureDependencies(MaterialAssetData& asset);
    bool                  decodeTextureInput(TextureCookInput& input, std::string* error);

    class TextureCookCache
    {
        public:
        TextureCookCache(const std::filesystem::path& outputDirectory,
                         const std::string&           sourceStem,
                         const AssetCookerOptions&    options,
                         AssetCookResult&             result);
        const AssetReference*
        findTexture(const std::string& identity, TextureCookRole role, const TextureSamplerDesc& sampler) const;
        AssetReference cookTexture(TextureCookInput             texture,
                                   TextureCookRole              role,
                                   const std::string&           outputSuffix,
                                   const std::string&           fallbackName,
                                   const std::filesystem::path& diagnosticSource,
                                   const TextureSamplerDesc&    sampler,
                                   const std::string&           identityOverride = {});

        private:
        const std::filesystem::path&           outputDirectory;
        const std::string&                     sourceStem;
        const AssetCookerOptions&              options;
        AssetCookResult&                       result;
        using TextureKey = std::tuple<std::string, TextureCookRole, TextureSamplerDesc>;
        std::map<TextureKey, AssetReference>   referencesByKey;
        std::set<std::string>                  outputNames;
        std::map<std::string, TextureCookRole> firstRoleByIdentity;
        std::set<std::string>                  reportedRoleConflicts;
    };
    void publishCookedFiles(AssetCookResult&                         result,
                            const std::filesystem::path&             sourcePath,
                            const std::vector<std::vector<uint8_t>>& bytes);
} // namespace gts::rendering::cooking_detail
