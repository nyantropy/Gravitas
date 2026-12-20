#include "AssetCompilerUsage.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>

#include "AssetCooker.h"
#include "AssetTypes.h"
#include "GtsModelCooker.h"
#include "TextureCooker.h"

int main(int argc, char** argv)
{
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
        isModelSource ? static_cast<gts::rendering::AssetCookResult>(
                            gts::rendering::GtsModelCooker::cookSourceAsset(sourcePath, options))
                      : gts::rendering::AssetCooker::cookSourceAsset(sourcePath, options);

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

    return result.succeeded() ? 0 : 1;
}
