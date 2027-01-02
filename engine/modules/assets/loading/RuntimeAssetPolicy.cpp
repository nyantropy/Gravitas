#include "RuntimeAssetPolicy.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace gts::assets
{
    namespace
    {
        std::string lowercase(std::string value)
        {
            std::transform(value.begin(),
                           value.end(),
                           value.begin(),
                           [](unsigned char ch)
                           {
                               return static_cast<char>(std::tolower(ch));
                           });
            return value;
        }
    } // namespace

    std::string cookedAssetName(std::string name, std::string fallback)
    {
        if (name.empty())
            name = std::move(fallback);

        for (char& ch : name)
        {
            const unsigned char value = static_cast<unsigned char>(ch);
            if (std::isalnum(value) == 0 && ch != '_' && ch != '-' && ch != '.')
                ch = '_';
        }

        if (name.empty())
            return "asset";
        return name;
    }

    bool isCookedMeshAssetPath(const std::filesystem::path& path)
    {
        const std::string extension = lowercase(path.extension().string());
        return extension == ".gmesh";
    }

    bool isCookedTextureAssetPath(const std::filesystem::path& path)
    {
        const std::string extension = lowercase(path.extension().string());
        return extension == ".gtex";
    }

    bool isRuntimeSourceMeshAssetPath(const std::filesystem::path& path)
    {
        const std::string extension = lowercase(path.extension().string());
        return extension == ".obj" || extension == ".gltf" || extension == ".glb";
    }

    bool isRuntimeSourceTextureAssetPath(const std::filesystem::path& path)
    {
        const std::string extension = lowercase(path.extension().string());
        return extension == ".png" || extension == ".jpg" || extension == ".jpeg";
    }

    bool runtimeSourceMeshFallbackSupported(const std::filesystem::path& path)
    {
        const std::string extension = lowercase(path.extension().string());
        return extension == ".obj";
    }

    bool runtimeSourceTextureFallbackSupported(const std::filesystem::path& path)
    {
        return isRuntimeSourceTextureAssetPath(path);
    }

    bool runtimeSourceAssetFallbackAllowed()
    {
        return runtimeSourceAssetPolicy() == RuntimeSourceAssetPolicy::DevelopmentFallback;
    }

    std::filesystem::path expectedCookedMeshAssetPath(const std::filesystem::path& sourcePath)
    {
        if (isCookedMeshAssetPath(sourcePath))
            return sourcePath;

        return sourcePath.parent_path() / (cookedAssetName(sourcePath.stem().string(), "asset") + ".gmesh");
    }

    std::filesystem::path expectedCookedCollisionAssetPath(const std::filesystem::path& sourcePath)
    {
        return sourcePath.parent_path() / (cookedAssetName(sourcePath.stem().string(), "asset") + ".collision.gmesh");
    }

    std::filesystem::path expectedCookedTextureAssetPath(const std::filesystem::path& sourcePath)
    {
        if (isCookedTextureAssetPath(sourcePath))
            return sourcePath;

        return sourcePath.parent_path() / (cookedAssetName(sourcePath.stem().string(), "texture") + ".gtex");
    }

    std::filesystem::path materialProduct(const std::filesystem::path& resources, const std::string& id)
    {
        return resources / "materials" / (id + ".gmat");
    }

    std::filesystem::path expectedCookedThumbnailPath(const std::filesystem::path& sourcePath)
    {
        return sourcePath.parent_path() / (cookedAssetName(sourcePath.stem().string(), "asset") + ".thumbnail.gtex");
    }

    std::filesystem::path expectedCookedModelAssetPath(const std::filesystem::path& sourcePath)
    {
        return sourcePath.parent_path() / (cookedAssetName(sourcePath.stem().string(), "asset") + ".gmodel");
    }

    RuntimeSourceAssetPolicy runtimeSourceAssetPolicy()
    {
        const char* value = std::getenv("GTS_RUNTIME_ASSET_POLICY");
        if (value)
        {
            const std::string_view policy(value);
            if (policy == "strict")
                return RuntimeSourceAssetPolicy::CookedOnly;
            if (policy != "development")
                throw std::invalid_argument("Invalid GTS_RUNTIME_ASSET_POLICY '" + std::string(policy) +
                                            "' (expected strict or development)");
        }
#if defined(GTS_SHIPPING_BUILD) || defined(GTS_DISABLE_RUNTIME_SOURCE_ASSET_FALLBACK)
        if (value)
            throw std::invalid_argument("GTS_RUNTIME_ASSET_POLICY=development requires source fallback support");
        return RuntimeSourceAssetPolicy::CookedOnly;
#else
        return RuntimeSourceAssetPolicy::DevelopmentFallback;
#endif
    }
} // namespace gts::assets
