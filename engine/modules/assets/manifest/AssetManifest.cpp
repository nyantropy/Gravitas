#include "AssetManifest.h"

#include <filesystem>
#include <unordered_map>
#include <utility>
#include <variant>
#include <stdexcept>
#include <string>

#include "AssetManifestPaths.h"
#include "AssetSerializers.h"
#include "ECSWorld.h"
#include "ColliderJson.h"
#include "GtsJsonParser.h"
#include "RuntimeAssetPolicy.h"

namespace gts::assets
{
    namespace
    {
        struct CollisionMeshesComponent
        {
            struct Entry
            {
                std::string           node;
                physics::TriangleMesh geometry;
            };
            std::unordered_map<std::string, Entry> meshes;
        };

        AssetManifest readManifest(const std::filesystem::path& path, const GtsJsonValue& root)
        {
            AssetManifest parsed;
            parsed.version     = root.requireInt32("version", {2, 2});
            parsed.id          = root.requireNonBlankString("id");
            parsed.displayName = root.requireString("displayName");
            if (parsed.displayName.empty())
                throw std::invalid_argument("Manifest displayName must not be empty");
            if (root.find("model") || root.find("fallbackTexture"))
                throw std::invalid_argument("Use only 'sourceModel' and optional 'baseColorTexture' for asset files");

            const auto& source = root.requireString("sourceModel");
            if (!isRuntimeSourceMeshAssetPath(source) || std::filesystem::path(source).has_parent_path())
                throw std::invalid_argument("sourceModel must name a model file beside the manifest");

            const auto directory =
                pathRelativeToResourceAssets(path.parent_path()).value_or(path.parent_path().filename());
            parsed.sourceModelPath = (directory / source).generic_string();
            if (const auto* texture = root.find("baseColorTexture"); texture && !texture->isNull())
            {
                const auto& name = root.requireString("baseColorTexture");
                if (!name.empty())
                {
                    if (!isRuntimeSourceTextureAssetPath(name) || std::filesystem::path(name).has_parent_path())
                        throw std::invalid_argument("baseColorTexture must name an image beside the manifest");
                    parsed.baseColorTexturePath = (directory / name).generic_string();
                }
            }

            if (const auto* mode = root.find("materialMode"); mode && !mode->isNull())
            {
                const auto& name = root.requireString("materialMode");
                if (name == "unlit_texture_override")
                {
                    if (parsed.baseColorTexturePath.empty())
                        throw std::invalid_argument("unlit_texture_override requires baseColorTexture");
                    parsed.materialMode = AssetMaterialMode::UnlitTextureOverride;
                }
                else if (name == "unlit_mesh_materials")
                    parsed.materialMode = AssetMaterialMode::UnlitMeshMaterials;
                else if (name != "cooked_mesh_materials")
                    throw std::invalid_argument("Unknown asset material mode '" + name + "'");
            }

            parsed.scale       = root.requireVec3("scale");
            const auto& bounds = root.requireObject("bounds");
            parsed.bounds.min  = bounds.requireVec3("min");
            parsed.bounds.max  = bounds.requireVec3("max");
            if (glm::any(glm::greaterThan(parsed.bounds.min, parsed.bounds.max)))
                throw std::invalid_argument("Manifest bounds min must not exceed max");

            parsed.baseAtGround = root.requireBool("baseAtGround");
            if (const auto* preview = root.find("preview"); preview && !preview->isNull())
            {
                const auto& settings = root.requireObject("preview");
                if (const auto* distance = settings.find("cameraDistance"); distance && !distance->isNull())
                {
                    parsed.preview.cameraDistance = settings.requireFloat("cameraDistance");
                    if (parsed.preview.cameraDistance <= 0.0f)
                        throw std::invalid_argument("preview.cameraDistance must be positive");
                }
            }

            if (root.find("cloth"))
            {
                for (const auto& entry : root.requireArray("cloth"))
                {
                    entry.requireOnlyKeys(
                        {"simulationNode", "garmentNode", "simulation", "spheres", "capsules", "layer"});
                    auto& binding          = parsed.cloth.emplace_back();
                    binding.simulationNode = entry.requireNonBlankString("simulationNode");
                    binding.garmentNode    = entry.requireNonBlankString("garmentNode");
                    binding.layer          = entry.int32Or("layer", 0, {.minimum = 0});
                    if (entry.find("simulation"))
                    {
                        const auto& simulation = entry.requireObject("simulation");
                        simulation.requireOnlyKeys({"enabled",
                                                    "gravity",
                                                    "damping",
                                                    "stretch",
                                                    "bend",
                                                    "attachment",
                                                    "thicknessMm",
                                                    "friction"});
                        auto& settings       = binding.settings;
                        settings.enabled     = simulation.boolOr("enabled", settings.enabled);
                        settings.gravity     = simulation.floatOr("gravity", settings.gravity, {0, 30});
                        settings.damping     = simulation.floatOr("damping", settings.damping, {0, 30});
                        settings.stretch     = simulation.floatOr("stretch", settings.stretch, {0, 1000});
                        settings.bend        = simulation.floatOr("bend", settings.bend, {0, 1000});
                        settings.attachment  = simulation.floatOr("attachment", settings.attachment, {0, 1000});
                        settings.thicknessMm = simulation.floatOr("thicknessMm", settings.thicknessMm, {0, 50});
                        settings.friction    = simulation.floatOr("friction", settings.friction, {0, 1});
                    }
                    const auto contactRadius = [](const GtsJsonValue& contact)
                    {
                        const float radius = contact.requireFloat("radius");
                        if (radius <= 0)
                            throw std::invalid_argument("Cloth contact radius must be positive");
                        return radius;
                    };
                    if (entry.find("spheres"))
                        for (const auto& sphere : entry.requireArray("spheres"))
                        {
                            sphere.requireOnlyKeys({"bone", "center", "radius"});
                            binding.spheres.push_back({sphere.requireNonBlankString("bone"),
                                                       sphere.requireVec3("center"),
                                                       contactRadius(sphere)});
                        }
                    if (entry.find("capsules"))
                        for (const auto& capsule : entry.requireArray("capsules"))
                        {
                            capsule.requireOnlyKeys({"bone", "start", "end", "radius"});
                            const auto start = capsule.requireVec3("start");
                            const auto end   = capsule.requireVec3("end");
                            if (start == end)
                                throw std::invalid_argument("Cloth capsule endpoints must differ");
                            binding.capsules.push_back(
                                {capsule.requireNonBlankString("bone"), start, end, contactRadius(capsule)});
                        }
                }
            }
            if (root.find("collisionNode"))
                parsed.collisionNode = root.requireNonBlankString("collisionNode");
            if (root.find("colliders"))
            {
                parsed.colliders = physics::readColliders(root, glm::scale(glm::mat4(1), parsed.scale));
                for (const auto& shape : parsed.colliders)
                    if (std::holds_alternative<physics::TriangleMesh>(shape.geometry) && parsed.collisionNode.empty())
                        throw std::invalid_argument("Mesh colliders require a collisionNode");
            }
            return parsed;
        }
    } // namespace

    std::string AssetManifest::runtimeModelPath() const
    {
        const auto source = std::filesystem::path("resources/assets") / sourceModelPath;
        const auto model  = expectedCookedModelAssetPath(source);
        if (std::filesystem::is_regular_file(model))
            return model.generic_string();

        const auto mesh = expectedCookedMeshAssetPath(source);
        if (std::filesystem::is_regular_file(mesh))
            return mesh.generic_string();

        throw std::runtime_error("Missing cooked asset '" + id + "' for " + source.generic_string());
    }

    void AssetManifest::bindColliderMeshes(ECSWorld& world, std::span<physics::ColliderShape> shapes) const
    {
        for (auto& shape : shapes)
        {
            if (!std::holds_alternative<physics::TriangleMesh>(shape.geometry))
                continue;
            if (collisionNode.empty())
                throw std::invalid_argument("Asset '" + id + "' has no collisionNode");

            auto& cache = world.hasAny<CollisionMeshesComponent>() ? world.getSingleton<CollisionMeshesComponent>()
                                                                   : world.createSingleton<CollisionMeshesComponent>();
            auto  existing = cache.meshes.find(sourceModelPath);
            if (existing == cache.meshes.end())
            {
                const auto path =
                    expectedCookedCollisionAssetPath(std::filesystem::path("resources/assets") / sourceModelPath);
                rendering::MeshAssetData mesh;
                std::string              error;
                if (!rendering::MeshAssetSerializer::readFile(path, mesh, &error))
                    throw std::runtime_error("Cannot load collision mesh " + path.string() + ": " + error);

                std::vector<glm::vec3> positions;
                positions.reserve(mesh.vertices.size());
                for (const auto& vertex : mesh.vertices)
                    positions.push_back(vertex.pos);
                try
                {
                    existing = cache.meshes
                                   .try_emplace(sourceModelPath,
                                                mesh.debugName,
                                                physics::TriangleMesh(std::move(positions), mesh.indices))
                                   .first;
                }
                catch (const std::invalid_argument& failure)
                {
                    throw std::runtime_error("Invalid collision mesh " + path.string() + ": " + failure.what());
                }
            }
            if (existing->second.node != collisionNode)
                throw std::runtime_error("Rebuild the collision node for asset '" + id + "'");
            shape.geometry = existing->second.geometry;
        }
    }

    bool loadAssetManifest(const std::string& path, AssetManifest& manifest, std::string* error)
    {
        try
        {
            manifest = loadAssetManifestOrThrow(path);
            return true;
        }
        catch (const std::runtime_error& failure)
        {
            if (error)
                *error = failure.what();
            return false;
        }
    }

    AssetManifest loadAssetManifestOrThrow(const std::string& path)
    {
        try
        {
            return readManifest(path, GtsJsonParser::loadFile(path));
        }
        catch (const std::invalid_argument& failure)
        {
            throw std::runtime_error("Invalid asset manifest '" + path + "': " + failure.what());
        }
    }

    AssetManifest saveAssetColliders(const std::filesystem::path& path,
                                     std::span<const physics::ColliderShape> shapes,
                                     const AssetManifest* expected)
    {
        auto root = GtsJsonParser::loadFile(path);
        if (expected)
        {
            const auto disk = readManifest(path, root);
            if (disk.id != expected->id || disk.sourceModelPath != expected->sourceModelPath ||
                disk.scale != expected->scale || disk.bounds != expected->bounds ||
                disk.collisionNode != expected->collisionNode || disk.colliders != expected->colliders)
                throw std::runtime_error("Asset changed on disk. Revert to load it before editing again.");
        }
        root.set("colliders", physics::writeColliders(shapes));
        auto updated = readManifest(path, root);
        GtsJsonParser::replaceFile(path, root);
        return updated;
    }
} // namespace gts::assets
