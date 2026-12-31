#include "AssetCompilerUsage.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "AssetCooker.h"
#include "MaterialResource.h"
#include "AssetSerializers.h"
#include "RuntimeAssetPolicy.h"
#include "AssetManifest.h"
#include "SceneComposition.h"
#include "AssetTypes.h"
#include "GtsModelCooker.h"
#include "RuntimeAssetPolicy.h"
#include "TextureCooker.h"

namespace
{
    namespace fs = std::filesystem;

    bool report(const gts::rendering::AssetCookResult& result)
    {
        for (const gts::rendering::AssetDiagnostic& diagnostic : result.diagnostics)
        {
            const char* severity = "unknown";
            switch (diagnostic.severity)
            {
            case gts::rendering::AssetDiagnosticSeverity::Info:
                severity = "info";
                break;
            case gts::rendering::AssetDiagnosticSeverity::Warning:
                severity = "warning";
                break;
            case gts::rendering::AssetDiagnosticSeverity::Error:
                severity = "error";
                break;
            }
            std::cerr << severity << " [" << diagnostic.code << "] " << diagnostic.message;
            if (!diagnostic.sourcePath.empty())
                std::cerr << " (" << diagnostic.sourcePath.string() << ")";
            std::cerr << '\n';
        }

        for (const gts::rendering::CookedAssetOutput& output : result.outputs)
        {
            const char* type = "unknown";
            switch (output.type)
            {
            case gts::rendering::CookedAssetOutputType::Mesh:
                type = "mesh";
                break;
            case gts::rendering::CookedAssetOutputType::Material:
                type = "material";
                break;
            case gts::rendering::CookedAssetOutputType::Model:
                type = "model";
                break;
            case gts::rendering::CookedAssetOutputType::Texture:
                type = "texture";
                break;
            case gts::rendering::CookedAssetOutputType::TextureDependency:
                type = "texture-dependency";
                break;
            }
            std::cout << type << " " << output.path.string() << " " << output.reference.logicalPath << '\n';
        }

        return result.succeeded();
    }

    int cookAssets(const fs::path& root, bool validateOnly)
    {
        std::set<fs::path> manifests;
        std::set<fs::path> sources;
        for (const auto& entry : fs::recursive_directory_iterator(root))
        {
            if (!entry.is_regular_file())
                continue;
            const auto& path = entry.path();
            if (path.filename() == "asset.json")
                manifests.insert(path);
            else if (gts::assets::isRuntimeSourceMeshAssetPath(path))
                sources.insert(path);
        }
        if (manifests.empty())
            throw std::runtime_error("No asset.json manifests found in " + root.string());

        // Validate the entire input set before publishing any cooked files.
        std::map<std::string, fs::path>                                         ids;
        std::vector<std::pair<fs::path, gts::rendering::GtsModelCookerOptions>> inputs;
        inputs.reserve(manifests.size());
        for (const auto& path : manifests)
        {
            const auto asset          = gts::assets::loadAssetManifestOrThrow(path.string());
            const auto [it, inserted] = ids.emplace(asset.id, path);
            if (!inserted)
                throw std::runtime_error("Duplicate asset ID '" + asset.id + "' in " + it->second.string() + " and " +
                                         path.string());

            const auto source = path.parent_path() / fs::path(asset.sourceModelPath).filename();
            if (!sources.erase(source))
                throw std::runtime_error("Missing model " + source.string() + " for " + path.string());

            fs::path texture;
            if (!asset.baseColorTexturePath.empty())
            {
                texture = path.parent_path() / fs::path(asset.baseColorTexturePath).filename();
                if (!fs::is_regular_file(texture))
                    throw std::runtime_error("Missing texture " + texture.string() + " for " + path.string());
            }
            if (!validateOnly || !asset.collisionNode.empty() || !asset.cloth.empty() ||
                asset.appearances != gts::assets::AssetAppearances{})
            {
                auto& options           = inputs.emplace_back(source, gts::rendering::GtsModelCookerOptions{}).second;
                options.outputDirectory = source.parent_path();
                options.baseColorTextureOverride = texture;
                options.collisionNode            = asset.collisionNode;
                options.cloth                    = asset.cloth;
                options.appearances              = asset.appearances;
                options.generateThumbnail        = !validateOnly;
                options.validateOnly             = validateOnly;
            }
        }
        if (!sources.empty())
            throw std::runtime_error("Model has no matching asset.json: " + sources.begin()->string());

        for (const auto& [source, options] : inputs)
        {
            const auto result = gts::rendering::GtsModelCooker::cookSourceAsset(source, options);
            if ((!validateOnly || result.hasErrors()) && !report(result))
                return 1;
        }
        return 0;
    }
} // namespace

int main(int argc, char** argv)
{
    if (argc == 5 && std::string_view(argv[1]) == "cook-material")
    {
        try
        {
            const gts::assets::AssetCatalog catalog(argv[2]);
            const auto                      surface = gts::assets::loadMaterial(argv[3], catalog);
            const auto                      path    = gts::assets::materialProduct(argv[4], surface.id);
            fs::create_directories(path.parent_path());
            std::string error;
            if (!gts::rendering::MaterialAssetSerializer::writeFile(surface.cook(catalog), path, &error))
                throw std::runtime_error(error);
            return 0;
        }
        catch (const std::exception& error)
        {
            std::cerr << "assetc: " << error.what() << '\n';
            return 1;
        }
    }
    if (argc == 3 && std::string_view(argv[1]) == "validate-project")
    {
        try
        {
            const fs::path root(argv[2]);
            if (!fs::is_directory(root))
                throw std::runtime_error("Missing resources directory: " + root.string());
            gts::scene::CompositionLibrary project(root);
            project.validateProject();
            if (!fs::exists(root / "assets") && !project.catalog().entries().empty())
                return 0;
            return cookAssets(root / "assets", true);
        }
        catch (const std::exception& error)
        {
            std::cerr << "assetc: " << error.what() << '\n';
            return 1;
        }
    }

    if (argc >= 3 && std::string_view(argv[1]) == "cook-assets")
    {
        const bool validateOnly = argc == 4 && std::string_view(argv[3]) == "--validate-only";
        if (argc != 3 && !validateOnly)
        {
            gts::assetc::printUsage();
            return 1;
        }
        try
        {
            return cookAssets(argv[2], validateOnly);
        }
        catch (const std::exception& error)
        {
            std::cerr << "assetc: " << error.what() << '\n';
            return 1;
        }
    }

    if (argc < 3 || std::string_view(argv[1]) != "import")
    {
        gts::assetc::printUsage();
        return 1;
    }

    const std::filesystem::path           sourcePath = argv[2];
    gts::rendering::GtsModelCookerOptions options;
    bool                                  validArguments = true;
    for (int i = 3; i < argc; ++i)
    {
        const std::string_view argument = argv[i];
        if (argument == "--output" && i + 1 < argc)
        {
            options.outputDirectory = argv[++i];
        }
        else if (argument == "--importer" && i + 1 < argc)
        {
            options.explicitImporter = argv[++i];
        }
        else if (argument == "--base-color-texture" && i + 1 < argc)
        {
            options.baseColorTextureOverride = argv[++i];
        }
        else if (argument == "--vertex-color-only")
        {
            options.vertexColorOnly = true;
        }
        else if (argument == "--texture-role" && i + 1 < argc)
        {
            gts::rendering::TextureCookRole role{};
            if (!gts::rendering::parseTextureCookRole(argv[++i], role))
            {
                validArguments = false;
                break;
            }
            options.textureRole = role;
        }
        else if (argument == "--single-mip")
        {
            options.generateTextureMipmaps = false;
        }
        else
        {
            validArguments = false;
            break;
        }
    }
    if (!validArguments)
    {
        gts::assetc::printUsage();
        return 1;
    }

    std::string extension = sourcePath.extension().string();
    std::transform(extension.begin(),
                   extension.end(),
                   extension.begin(),
                   [](unsigned char character)
                   {
                       return static_cast<char>(std::tolower(character));
                   });
    const bool isModelSource =
        options.explicitImporter == "obj" || options.explicitImporter == "gltf" ||
        (options.explicitImporter.empty() && (extension == ".obj" || extension == ".gltf" || extension == ".glb"));
    const gts::rendering::AssetCookResult result =
        isModelSource ? gts::rendering::GtsModelCooker::cookSourceAsset(sourcePath, options)
                      : gts::rendering::AssetCooker::cookSourceAsset(sourcePath, options);

    return report(result) ? 0 : 1;
}
