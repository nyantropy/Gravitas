#include "Uuid.h"
#include "AssetManifest.h"

#include <array>
#include <algorithm>
#include <set>
#include <filesystem>
#include <variant>
#include <stdexcept>
#include <string>

#include "AssetManifestPaths.h"
#include "ColliderJson.h"
#include "GtsJsonParser.h"
#include "RuntimeAssetPolicy.h"

namespace gts::assets
{
    AssetManifestBounds AssetManifestBounds::transformed(const glm::mat4& matrix) const
    {
        const auto middle = glm::vec3(matrix * glm::vec4((min + max) * 0.5f, 1));
        const auto half   = (max - min) * 0.5f;
        const auto extent = glm::abs(glm::vec3(matrix[0])) * half.x +
                            glm::abs(glm::vec3(matrix[1])) * half.y +
                            glm::abs(glm::vec3(matrix[2])) * half.z;
        return {middle - extent, middle + extent};
    }

    namespace
    {
        constexpr std::array colorNames{"combined", "solid", "vertex_color", "texture"};

        MaterialColorSource readSource(const std::string& value)
        {
            const auto found = std::ranges::find(colorNames, value);
            if (found == colorNames.end())
                throw std::invalid_argument("Unknown color source '" + value + "'");
            return static_cast<MaterialColorSource>(found - colorNames.begin());
        }

        Appearance readAppearance(const GtsJsonValue& value, bool named)
        {
            Appearance result;
            if (named)
            {
                value.requireOnlyKeys({"name", "colorSource", "materials", "parts", "assignments"});
                result.name = value.requireNonBlankString("name");
            }
            else
                value.requireOnlyKeys({"colorSource", "materials", "parts", "assignments"});
            if (value.find("colorSource"))
                result.colorSource = readSource(value.requireString("colorSource"));
            if (value.find("assignments"))
                for (const auto& entry : value.requireArray("assignments"))
                {
                    entry.requireOnlyKeys({"slot", "materialId"});
                    const auto& slot = entry.requireNonBlankString("slot");
                    const auto& id   = entry.requireString("materialId");
                    if (!id.empty() && !Uuid::valid(id))
                        throw std::invalid_argument("Invalid material ID: " + id);
                    if (!result.assignments.emplace(slot, id).second)
                        throw std::invalid_argument("Duplicate assignment to " + slot);
                }
            std::set<std::string> materials;
            if (value.find("materials"))
                for (const auto& entry : value.requireArray("materials"))
                {
                    entry.requireOnlyKeys({"material", "source"});
                    const auto& name = entry.requireNonBlankString("material");
                    if (!materials.insert(name).second)
                        throw std::invalid_argument("Duplicate color source for " + name);
                    result.materials.push_back({name, readSource(entry.requireString("source"))});
                }
            std::set<std::pair<std::string, std::string>> parts;
            if (value.find("parts"))
                for (const auto& entry : value.requireArray("parts"))
                {
                    entry.requireOnlyKeys({"node", "material", "visible"});
                    const auto& node     = entry.requireString("node");
                    const auto& material = entry.requireNonBlankString("material");
                    if (!parts.emplace(node, material).second)
                        throw std::invalid_argument("Duplicate visibility for " + node + " / " + material);
                    result.parts.push_back({node, material, entry.requireBool("visible")});
                }
            return result;
        }

        GtsJsonValue writeAppearance(const Appearance& appearance)
        {
            GtsJsonValue result(GtsJsonValue::Object{});
            if (!appearance.name.empty())
                result.set("name", appearance.name);
            if (appearance.colorSource)
                result.set("colorSource", colorNames.at(static_cast<size_t>(*appearance.colorSource)));
            GtsJsonValue::Array assignments;
            for (const auto& [slot, id] : appearance.assignments)
                assignments.emplace_back(GtsJsonValue::Object{{"slot", slot}, {"materialId", id}});
            if (!assignments.empty())
                result.set("assignments", std::move(assignments));
            GtsJsonValue::Array materials;
            for (const auto& color : appearance.materials)
                materials.emplace_back(GtsJsonValue::Object{
                    {"material", color.material}, {"source", colorNames.at(static_cast<size_t>(color.source))}});
            if (!materials.empty())
                result.set("materials", std::move(materials));
            GtsJsonValue::Array parts;
            for (const auto& part : appearance.parts)
                parts.emplace_back(
                    GtsJsonValue::Object{{"node", part.node}, {"material", part.material}, {"visible", part.visible}});
            if (!parts.empty())
                result.set("parts", std::move(parts));
            return result;
        }

        AssetManifest readManifest(const std::filesystem::path& path, const GtsJsonValue& root)
        {
            AssetManifest parsed;
            parsed.version = root.requireInt32("version");
            if (parsed.version != 4)
                throw std::invalid_argument("Unsupported model manifest version, expected 4");
            parsed.id = root.requireNonBlankString("id");
            if (!Uuid::valid(parsed.id))
                throw std::invalid_argument("Invalid model UUID: " + parsed.id);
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

            if (root.find("appearances"))
            {
                const auto& section = root.requireObject("appearances");
                section.requireOnlyKeys({"defaults", "variants"});
                if (section.find("defaults"))
                    parsed.appearances.defaults = readAppearance(section.requireObject("defaults"), false);
                std::set<std::string> names;
                if (section.find("variants"))
                    for (const auto& variant : section.requireArray("variants"))
                    {
                        auto value = readAppearance(variant, true);
                        if (!names.insert(value.name).second)
                            throw std::invalid_argument("Duplicate appearance '" + value.name + "'");
                        parsed.appearances.variants.push_back(std::move(value));
                    }
                if (parsed.materialMode == AssetMaterialMode::UnlitTextureOverride &&
                    parsed.appearances != AssetAppearances{})
                    throw std::invalid_argument("Appearance selection requires authored mesh materials");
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

    namespace
    {
        AssetManifest saveEdits(const std::filesystem::path&            path,
                                std::span<const physics::ColliderShape> shapes,
                                const AssetManifest*                    expected,
                                const AssetAppearances*                 appearances,
                                std::span<const AppearancePart>         parts)
        {
            auto root = GtsJsonParser::loadFile(path);
            if (expected)
            {
                const auto disk = readManifest(path, root);
                if (disk.id != expected->id || disk.sourceModelPath != expected->sourceModelPath ||
                    disk.scale != expected->scale || disk.bounds != expected->bounds ||
                    disk.collisionNode != expected->collisionNode || disk.colliders != expected->colliders ||
                    (appearances && (disk.materialMode != expected->materialMode ||
                                     disk.baseColorTexturePath != expected->baseColorTexturePath ||
                                     disk.appearances != expected->appearances)))
                    throw std::runtime_error("Asset changed on disk. Revert to load it before editing again.");
            }
            if (!expected || !std::ranges::equal(shapes, expected->colliders))
                root.set("colliders", physics::writeColliders(shapes));
            if (appearances && *appearances != expected->appearances)
            {
                validateAppearances(parts, *appearances);
                GtsJsonValue::Array variants;
                for (const auto& variant : appearances->variants)
                    variants.push_back(writeAppearance(variant));
                root.set("appearances",
                         GtsJsonValue::Object{{"defaults", writeAppearance(appearances->defaults)},
                                              {"variants", std::move(variants)}});
            }
            auto updated = readManifest(path, root);
            GtsJsonParser::replaceFile(path, root);
            return updated;
        }
    } // namespace

    AssetManifest saveAssetEdits(const std::filesystem::path&            path,
                                 std::span<const physics::ColliderShape> shapes,
                                 const AssetAppearances&                 appearances,
                                 std::span<const AppearancePart>         parts,
                                 const AssetManifest&                    expected)
    {
        return saveEdits(path, shapes, &expected, &appearances, parts);
    }

    AssetManifest saveAssetColliders(const std::filesystem::path&            path,
                                     std::span<const physics::ColliderShape> shapes,
                                     const AssetManifest*                    expected)
    {
        return saveEdits(path, shapes, expected, nullptr, {});
    }
} // namespace gts::assets
