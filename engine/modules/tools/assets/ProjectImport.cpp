#include "ProjectImport.h"
#include "AssetBrowserSession.h"
#include "AssetCooker.h"
#include "GtsGltfModelImporter.h"
#include "GtsJsonParser.h"
#include "GtsModelCooker.h"
#include "GtsModelImportResult.h"
#include "GtsPaths.h"
#include "RuntimeAssetPolicy.h"
#include "SceneComposition.h"
#include "SourceFile.h"
#include "TextureCooker.h"
#include "ToolCommand.h"
#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <vector>

namespace gts::tools
{
    namespace fs = std::filesystem;
    void importResource(const ResourceTarget& target, const AssetDocument* previous)
    {
        const auto root    = fs::weakly_canonical(GtsPaths::getProjectRoot() / "resources");
        const auto runtime = fs::absolute("resources");
        if (fs::weakly_canonical(runtime) != runtime || runtime == root)
            throw std::runtime_error("Run the editor from a separate build directory");
        const bool model   = target.type == ResourceType::Model;
        const bool replace = target.purpose == CreatePurpose::Reimport;
        if (replace &&
            (!previous || !previous->editable || previous->dirty() || previous->prefab || previous->surface ||
             model == previous->texture.has_value() || previous->revision != sourceRevision(previous->manifestPath)))
            throw std::runtime_error("Open a saved, current project asset before reimport");
        const auto destination = !replace ? target.destination()
                                 : model  ? fs::path(previous->manifestPath).parent_path()
                                          : fs::path(previous->manifestPath).replace_extension();
        if (replace && !model && target.source.extension() != destination.extension())
            throw std::runtime_error("Choose an image with the same extension as the original");
        const auto relative = destination.lexically_relative(root);
        const auto staged   = runtime / relative;
        if (relative.empty() || relative.begin()->string() == ".." ||
            fs::weakly_canonical(destination) != destination || fs::weakly_canonical(staged) != staged)
            throw std::runtime_error("Choose a project destination without symbolic links");
        if (!replace && fs::exists(staged))
            throw std::runtime_error("Runtime destination already exists. Rebuild to prune deleted resources.");
        scene::CompositionLibrary project(root);
        project.validateProject();
        if (!replace && model)
            for (const auto& [key, entry] : project.catalog().entries())
                if (key.kind == assets::AssetKind::Model && key.id == target.id)
                    throw std::runtime_error("Duplicate model UUID");
        const auto work = runtime.parent_path() / ".project-import";
        if (!fs::create_directory(work))
            throw std::runtime_error("Another import is pending at " + work.string());
        const auto output   = work / "resources" / relative;
        const auto package  = model ? output : output.parent_path();
        const auto manifest = package / "asset.json";

        struct Product
        {
            fs::path input, destination, backup;
            bool     replaced = false, published = false;
        };
        std::vector<Product> products;
        try
        {
            fs::create_directories(package);
            rendering::AssetCookResult result;
            if (model)
            {
                if (target.source.extension() != ".glb")
                    throw std::runtime_error("Select a self-contained .glb");
                const auto file   = replace ? fs::path(previous->manifest.sourceModelPath).filename()
                                            : fs::path(destination.filename().string() + ".glb");
                const auto source = package / file;
                fs::copy_file(target.source, source);
                const auto imported = GtsGltfModelImporter{}.importAsset({source, true});
                if (!imported.asset())
                    throw std::runtime_error(imported.diagnostics().empty() ? "GLB has no model"
                                                                            : imported.diagnostics().back().message);
                rendering::GtsModelCookerOptions options;
                options.outputDirectory   = package;
                options.generateThumbnail = true;
                GtsJsonValue json(GtsJsonValue::Object{{"version", assets::AssetManifest{}.version},
                                                       {"id", target.id},
                                                       {"displayName", target.name},
                                                       {"sourceModel", file.string()},
                                                       {"materialMode", "cooked_mesh_materials"},
                                                       {"scale", glm::vec3(1)},
                                                       {"baseAtGround", true}});
                if (replace)
                {
                    const auto& saved = previous->manifest;
                    const auto  old   = GtsGltfModelImporter{}.importAsset({destination / file, true});
                    if (!old.asset())
                        throw std::runtime_error("Cannot check existing GLB slots and animation clips");
                    const auto checkNames = [](const auto& before, const auto& after, const std::string& kind)
                    {
                        for (const auto& item : before)
                            if (!item.name.empty())
                            {
                                const auto matches = [&](auto& candidate)
                                {
                                    return candidate.name == item.name;
                                };
                                if (std::ranges::count_if(after, matches) != std::ranges::count_if(before, matches))
                                    throw std::runtime_error("Keep the exported " + kind + " named " + item.name);
                            }
                    };
                    checkNames(old.asset()->materials, imported.asset()->materials, "slot");
                    checkNames(old.bundle()->animationClips, imported.bundle()->animationClips, "clip");
                    json                  = GtsJsonParser::loadFile(previous->manifestPath);
                    options.appearances   = saved.appearances;
                    options.cloth         = saved.cloth;
                    options.collisionNode = saved.collisionNode;
                    if (!saved.baseColorTexturePath.empty())
                    {
                        const auto image = fs::path(saved.baseColorTexturePath).filename();
                        fs::copy_file(destination / image, package / image);
                        options.baseColorTextureOverride = package / image;
                    }
                }
                result = rendering::GtsModelCooker::cookModelBundle(*imported.bundle(), source, options);
                if (result.succeeded())
                {
                    if (!result.visualBounds.valid)
                        throw std::runtime_error("Model has no visible triangles");
                    json.set("bounds",
                             GtsJsonValue::Object{{"min", result.visualBounds.min}, {"max", result.visualBounds.max}});
                    GtsJsonParser::replaceFile(manifest, json);
                    assets::loadAssetManifestOrThrow(manifest.string());
                    if (replace && previous->revision != sourceRevision(previous->manifestPath))
                        throw std::runtime_error("Manifest changed during reimport");
                    fs::copy_file(source, work / "model.glb");
                    fs::copy_file(manifest, work / "manifest.json");
                    products.push_back({work / "model.glb", destination / file, work / "old.glb"});
                    products.push_back({work / "manifest.json", destination / "asset.json", work / "old.json"});
                    products.push_back({package, staged, work / "old-package"});
                }
            }
            else
            {
                rendering::AssetCookerOptions options;
                options.outputDirectory = package;
                const auto& textureRole = replace ? previous->texture->role : target.textureRole;
                options.generateTextureMipmaps =
                    replace ? previous->texture->mipmaps : (textureRole != "ui" && textureRole != "font-atlas");
                if (!rendering::parseTextureCookRole(textureRole, options.textureRole))
                    throw std::runtime_error("Select a texture usage");
                fs::copy_file(target.source, output);
                result              = rendering::AssetCooker::cookSourceAsset(output, options);
                const auto metadata = work / "image.meta";
                if (replace)
                    fs::copy_file(previous->manifestPath, metadata);
                else
                {
                    GtsJsonParser::replaceFile(metadata,
                                               GtsJsonValue::Object{{"version", 1},
                                                                    {"id", target.id},
                                                                    {"displayName", target.name},
                                                                    {"role", textureRole},
                                                                    {"mipmaps", options.generateTextureMipmaps}});
                    fs::copy_file(metadata, work / "source.meta");
                    products.push_back({work / "source.meta", destination.string() + ".meta", {}});
                }
                products.push_back({metadata, staged.string() + ".meta", work / "old.meta"});
                fs::copy_file(output, work / "image");
                products.push_back({work / "image", destination, work / "old-source"});
                products.push_back({output, staged, work / "old-staged"});
                products.push_back({assets::expectedCookedTextureAssetPath(output),
                                    assets::expectedCookedTextureAssetPath(staged),
                                    work / "old.gtex"});
            }
            for (const auto& diagnostic : result.diagnostics)
                if (diagnostic.severity == rendering::AssetDiagnosticSeverity::Error)
                    throw std::runtime_error(diagnostic.message);
            // Keep the installed package until validation and every write have succeeded.
            for (auto& product : products)
            {
                fs::create_directories(product.destination.parent_path());
                if (fs::exists(fs::symlink_status(product.destination)))
                {
                    if (!replace || fs::is_symlink(product.destination))
                        throw std::runtime_error("Refusing to overwrite " + product.destination.string());
                    fs::rename(product.destination, product.backup);
                    product.replaced = true;
                }
                fs::rename(product.input, product.destination);
                product.published = true;
            }
        }
        catch (...)
        {
            for (auto& p : products)
            {
                if (p.published)
                    fs::rename(p.destination, p.input);
                if (p.replaced)
                    fs::rename(p.backup, p.destination);
            }
            std::error_code ignored;
            fs::remove_all(work, ignored);
            throw;
        }
        fs::remove_all(work);
    }
} // namespace gts::tools
