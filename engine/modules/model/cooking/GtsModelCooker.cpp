#include "GtsModelCooker.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <exception>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>

#include "ModelBundleSerializer.h"
#include "ClothPreparation.h"
#include "ModelThumbnail.h"
#include "AssetSerializers.h"
#include "RuntimeAssetPolicy.h"
#include "GtsScalarImagePacking.h"
#include "GtsObjModelImporter.h"
#include "GtsGltfModelImporter.h"
#include "GtsImageDecode.h"
#include "GtsStaticMeshPreparation.h"
#include "GtsModelImportResult.h"
#include "GtsModelAsset.h"
#include "GtsModelImportBundleValidation.h"
#include "TextureCooker.h"

#include "AssetCookingSupport.h"
#include "MeshAssetGeometry.h"
#include "TriangleMesh.h"
namespace gts::rendering
{
    using namespace cooking_detail;

    AssetCookResult GtsModelCooker::cookModelBundle(const GtsModelImportBundle&  bundle,
                                                    const std::filesystem::path& sourcePath,
                                                    const GtsModelCookerOptions& options)
    {
        AssetCookResult result;
        if (!bundle.model)
        {
            addCookDiagnostic(result,
                              AssetDiagnosticSeverity::Error,
                              "ASSET_COOK_MODEL_REQUIRED",
                              "This cooking target requires a model",
                              sourcePath);
            return result;
        }
        const auto& model      = *bundle.model;
        const auto  validation = validateGtsModelImportBundle(bundle);
        for (const auto& diagnostic : validation.diagnostics)
            addCookDiagnostic(result,
                              AssetDiagnosticSeverity::Error,
                              diagnostic.code,
                              diagnostic.location + ": " + diagnostic.message,
                              sourcePath);

        // Storage capability policy is separate from canonical-domain validity.
        if (model.meshes.empty())
            addCookDiagnostic(result,
                              AssetDiagnosticSeverity::Error,
                              "ASSET_COOK_NO_MESHES",
                              "This cooking target requires model geometry",
                              sourcePath);

        if (result.hasErrors())
            return result;

        bool rigid = bundle.hierarchies.empty() && bundle.animationClips.empty() && model.hierarchyUses.empty() &&
                     model.skinBindings.empty() && model.cloth.empty();
        for (const auto& mesh : model.meshes)
        {
            for (const auto& primitive : mesh.primitives)
            {
                if (!primitive.morphTargets.empty() || primitive.cloth)
                    rigid = false;
                for (const auto& attribute : primitive.attributes)
                    if (attribute.semantic == GtsVertexSemantic::Joints ||
                        attribute.semantic == GtsVertexSemantic::Weights)
                        rigid = false;
            }
        }
        if (model.skinBindings.empty() && !options.cloth.empty())
        {
            addCookDiagnostic(result,
                              AssetDiagnosticSeverity::Error,
                              "ASSET_CLOTH_STATIC",
                              "Cloth requires a skinned model",
                              sourcePath);
            return result;
        }
        // Only the genuinely single, identity-root representation can omit a model file.
        const bool flat = rigid && model.meshes.size() == 1 && model.nodes.size() == 1 &&
                          model.nodes[0].meshIndex == 0 && model.nodes[0].localTransform == glm::mat4(1.0f);
        if (!flat && (options.vertexColorOnly || !options.baseColorTextureOverride.empty()))
        {
            addCookDiagnostic(result,
                              AssetDiagnosticSeverity::Error,
                              "ASSET_COOK_MATERIAL_OVERRIDE",
                              "Material overrides require a flat static mesh",
                              sourcePath);
            return result;
        }
        if (!rigid && !options.collisionNode.empty())
        {
            addCookDiagnostic(result,
                              AssetDiagnosticSeverity::Error,
                              "ASSET_COLLISION_ANIMATED",
                              "Collision nodes require a static model",
                              sourcePath);
            return result;
        }

        if (flat)
        {
            // v1 has only UV0; reject image bindings that preparation cannot realize.
            // v2 preserves each range’s input flags and still uses one UV set.
            const auto checkBinding = [&](const GtsModelImageBinding& binding)
            {
                if (binding.texCoordSet != 0)
                    addCookDiagnostic(result,
                                      AssetDiagnosticSeverity::Error,
                                      "ASSET_COOK_UV_SET_UNSUPPORTED",
                                      "Flat mesh materials require UV0",
                                      sourcePath);
            };
            for (const auto& material : model.materials)
            {
                for (const auto& binding : {material.baseColorImage, material.normalImage, material.emissiveImage})
                    if (binding)
                        checkBinding(*binding);
                for (const auto& binding :
                     {material.metallicImage, material.roughnessImage, material.ambientOcclusionImage})
                    if (binding)
                        checkBinding(binding->image);
            }

            if (result.hasErrors())
                return result;
        }
        std::optional<uint32_t> collisionMesh;
        glm::mat4               collisionTransform(1);
        if (!options.collisionNode.empty())
        {
            // Canonical import has already validated the node tree. Bake the full authored
            // transform once so every placement uses the same model-space surface.
            std::vector<std::optional<size_t>> parents(model.nodes.size());
            std::optional<size_t>              proxy;
            for (size_t i = 0; i < model.nodes.size(); ++i)
            {
                const auto& node = model.nodes[i];
                for (auto child : node.children)
                    parents[child] = i;
                if (node.name != options.collisionNode)
                    continue;
                if (proxy)
                {
                    addCookDiagnostic(result,
                                      AssetDiagnosticSeverity::Error,
                                      "ASSET_COLLISION_NODE",
                                      "Ambiguous collision node: " + options.collisionNode,
                                      sourcePath);
                    return result;
                }
                proxy         = i;
                collisionMesh = node.meshIndex;
            }
            if (!collisionMesh || std::ranges::count(model.nodes, collisionMesh, &GtsModelNode::meshIndex) != 1 ||
                std::ranges::none_of(model.nodes,
                                     [&](const auto& node)
                                     {
                                         return node.meshIndex && node.meshIndex != collisionMesh;
                                     }))
            {
                addCookDiagnostic(result,
                                  AssetDiagnosticSeverity::Error,
                                  "ASSET_COLLISION_NODE",
                                  "Expected a unique mesh on '" + options.collisionNode +
                                      "' and separate visual geometry",
                                  sourcePath);
                return result;
            }
            for (auto i = proxy; i; i = parents[*i])
                collisionTransform = model.nodes[*i].localTransform * collisionTransform;
        }

        if (flat || collisionMesh)
        {
            const size_t meshIndex = collisionMesh.value_or(0);
            const auto   prepared  = prepareGtsStaticMesh(model.meshes[meshIndex]);
            for (const auto& diagnostic : prepared.diagnostics())
                addCookDiagnostic(
                    result,
                    diagnostic.severity == GtsModelDiagnosticSeverity::Error ? AssetDiagnosticSeverity::Error
                                                                             : AssetDiagnosticSeverity::Warning,
                    diagnostic.code,
                    "mesh[" + std::to_string(meshIndex) + "] " + diagnostic.location + ": " + diagnostic.message,
                    sourcePath);
            if (!prepared.succeeded())
                return result;
            const auto&   geometry = *prepared.mesh();
            MeshAssetData mesh;
            mesh.debugName         = model.meshes[meshIndex].name;
            mesh.vertices          = geometry.vertices;
            mesh.indices           = geometry.indices;
            mesh.attributes        = geometry.metadata.attributes;
            mesh.generatedNormals  = geometry.metadata.generatedNormals;
            mesh.generatedTangents = geometry.metadata.generatedTangents;
            if (collisionMesh)
            {
                mesh.debugName = options.collisionNode;
                std::vector<glm::vec3> positions;
                positions.reserve(mesh.vertices.size());
                for (auto& vertex : mesh.vertices)
                {
                    vertex.pos = glm::vec3(collisionTransform * glm::vec4(vertex.pos, 1));
                    positions.push_back(vertex.pos);
                }
                try
                {
                    physics::TriangleMesh{std::move(positions), mesh.indices};
                }
                catch (const std::invalid_argument& error)
                {
                    addCookDiagnostic(
                        result, AssetDiagnosticSeverity::Error, "ASSET_COLLISION_GEOMETRY", error.what(), sourcePath);
                    return result;
                }
            }
            mesh.bounds = computeAssetBounds(mesh.vertices);
            for (const auto& primitive : geometry.primitives)
                mesh.submeshes.push_back({primitive.firstIndex,
                                          primitive.indexCount,
                                          {},
                                          mesh.debugName + "_primitive_" + std::to_string(mesh.submeshes.size()),
                                          primitive.metadata.attributes});
            if (mesh.generatedNormals)
                addCookDiagnostic(result,
                                  AssetDiagnosticSeverity::Warning,
                                  "ASSET_COOK_GENERATED_NORMALS",
                                  "mesh[" + std::to_string(meshIndex) +
                                      "]: static preparation generated missing normals",
                                  sourcePath);
            if (mesh.generatedTangents)
                addCookDiagnostic(result,
                                  AssetDiagnosticSeverity::Warning,
                                  "ASSET_COOK_GENERATED_TANGENTS",
                                  "mesh[" + std::to_string(meshIndex) +
                                      "]: static preparation generated missing tangents",
                                  sourcePath);
            result.meshes.push_back(std::move(mesh));
        }

        const auto outputDirectory = outputDirectoryFor(sourcePath, options);
        const auto sourceStem      = assets::cookedAssetName(sourcePath.stem().string(), "asset");
        if (flat)
        {
            TextureCookCache cache(outputDirectory, sourceStem, options, result);
            // Reuse the existing image decoder/mip machinery, never legacy model DTOs.
            const auto textureInputForImage = [&](uint32_t index)
            {
                const auto&      image = model.images[index];
                TextureCookInput texture;
                texture.debugName = image.name;
                if (const auto* path = std::get_if<std::filesystem::path>(&image.source))
                {
                    texture.source     = TextureCookSource::ExternalFile;
                    texture.sourcePath = *path;
                }
                else
                {
                    const auto& embedded  = std::get<GtsModelEmbeddedImage>(image.source);
                    texture.source        = TextureCookSource::EmbeddedBytes;
                    texture.embeddedBytes = embedded.bytes;
                    texture.logicalPath   = sourceStem + "_image_" + std::to_string(index);
                }
                return texture;
            };
            const auto cookTextureBinding = [&](const std::optional<GtsModelImageBinding>& binding,
                                                MaterialTextureRole                        role,
                                                const std::string&                         name)
            {
                if (!binding)
                    return AssetReference{};
                return cache.cookTexture(textureInputForImage(binding->imageIndex),
                                         cookRoleForMaterialRole(role),
                                         materialRoleSuffix(role),
                                         name,
                                         sourcePath,
                                         binding->sampler);
            };
            const auto decodeScalarImage =
                [&](const GtsModelScalarImageBinding& binding) -> std::optional<TextureCookInput>
            {
                auto        texture = textureInputForImage(binding.image.imageIndex);
                std::string error;
                const bool  loaded = decodeTextureInput(texture, &error);
                if (!loaded)
                {
                    addCookDiagnostic(result,
                                      AssetDiagnosticSeverity::Error,
                                      "ASSET_COOK_SCALAR_IMAGE_FAILED",
                                      "Cannot decode scalar image: " + error,
                                      sourcePath);
                    return std::nullopt;
                }
                return texture;
            };
            const auto scalarTextureIdentityPart = [](const std::optional<GtsModelScalarImageBinding>& binding)
            {
                return binding ? std::to_string(binding->image.imageIndex) + "_" +
                                     std::to_string(static_cast<int>(binding->channel))
                               : "none";
            };
            const auto cookPackedScalarTexture = [&](const std::optional<GtsModelScalarImageBinding>& first,
                                                     const std::optional<GtsModelScalarImageBinding>& second,
                                                     bool                                             metallicRoughness,
                                                     const std::string&                               name)
            {
                if (!first && !second)
                    return AssetReference{};
                const auto role =
                    metallicRoughness ? TextureCookRole::MetallicRoughness : TextureCookRole::AmbientOcclusion;
                const auto identity =
                    "scalar:" + scalarTextureIdentityPart(first) + ":" + scalarTextureIdentityPart(second);
                const auto& sampler = (first ? *first : *second).image.sampler;
                if (const auto* cached = cache.findTexture(identity, role, sampler))
                    return *cached;
                const auto a = first ? decodeScalarImage(*first) : std::nullopt;
                const auto b = second ? decodeScalarImage(*second) : std::nullopt;
                if ((first && !a) || (second && !b))
                    return AssetReference{};
                if (a && b && (a->width != b->width || a->height != b->height))
                {
                    addCookDiagnostic(
                        result,
                        AssetDiagnosticSeverity::Error,
                        "ASSET_COOK_SCALAR_IMAGE_SIZE",
                        "Metallic and roughness images must have equal dimensions for v1 packing; resample "
                        "them before cooking",
                        sourcePath);
                    return AssetReference{};
                }
                TextureCookInput packed;
                packed.width              = a ? a->width : b->width;
                packed.height             = a ? a->height : b->height;
                packed.sourceChannelCount = 4;
                packed.debugName          = (!first || !second || first->image.imageIndex == second->image.imageIndex)
                                                ? textureOutputStemFor(a ? *a : *b, sourceStem + "_" + name)
                                                : sourceStem + "_" + name;
                packed.logicalPath        = packed.debugName;
                std::array<std::optional<GtsScalarImageChannel>, 4> channels;
                if (a)
                    channels[metallicRoughness ? 2 : 0] = GtsScalarImageChannel{
                        a->width, a->height, a->rgba8Pixels, static_cast<uint32_t>(first->channel)};
                if (b)
                    channels[1] = GtsScalarImageChannel{
                        b->width, b->height, b->rgba8Pixels, static_cast<uint32_t>(second->channel)};
                GtsDecodedImage pixels;
                std::string     packingError;
                if (!packGtsScalarImages(channels, pixels, &packingError))
                {
                    addCookDiagnostic(result,
                                      AssetDiagnosticSeverity::Error,
                                      "ASSET_COOK_SCALAR_IMAGE_SIZE",
                                      packingError,
                                      sourcePath);
                    return AssetReference{};
                }
                packed.rgba8Pixels = std::move(pixels.rgba8Pixels);
                const auto suffix  = metallicRoughness ? "_metallic_roughness" : "_ao";
                const auto reference =
                    cache.cookTexture(std::move(packed), role, suffix, name, sourcePath, sampler, identity);
                // Preserve external source provenance for each input of a derived scalar texture.
                for (auto& texture : result.textures)
                    if (texture.id == reference.id)
                        for (const auto* input : {a ? &*a : nullptr, b ? &*b : nullptr})
                            if (input && !input->sourcePath.empty())
                                addUniqueReference(texture.dependencies,
                                                   AssetReference::fromLogicalPath(input->sourcePath.generic_string()));
                return reference;
            };

            std::vector<AssetReference> materialReferences;
            std::set<std::string>       materialNames;
            const auto                  cookMaterialAsset = [&](const GtsModelMaterial& imported, bool isDefault)
            {
                std::string name =
                    assets::cookedAssetName(imported.name, "material_" + std::to_string(materialReferences.size()));
                const auto baseName = name;
                for (uint32_t i = 1; !materialNames.insert(name).second; ++i)
                    name = baseName + "_" + std::to_string(i);
                const auto        path      = outputDirectory / (sourceStem + "_" + name + ".gmat");
                const auto        reference = referenceForCookedOutput(path);
                MaterialAssetData material;
                material.id                       = reference.id;
                material.debugName                = imported.name;
                material.baseColor                = imported.baseColor;
                material.metallic                 = imported.metallic;
                material.roughness                = imported.roughness;
                material.normalScale              = imported.normalScale;
                material.ambientOcclusionStrength = imported.ambientOcclusionStrength;
                material.emissiveFactor           = imported.emissiveFactor;
                material.emissiveStrength         = imported.emissiveStrength;
                switch (imported.alphaMode)
                {
                case GtsModelAlphaMode::Opaque:
                    material.renderState.alphaMode = MaterialAlphaMode::Opaque;
                    break;
                case GtsModelAlphaMode::Mask:
                    material.renderState.alphaMode = MaterialAlphaMode::Mask;
                    break;
                case GtsModelAlphaMode::Blend:
                    material.renderState.alphaMode = MaterialAlphaMode::Blend;
                    break;
                }
                material.renderState.alphaCutoff = imported.alphaCutoff;
                material.renderState.doubleSided = imported.doubleSided;
                material.renderState.depthWrite  = imported.alphaMode != GtsModelAlphaMode::Blend;
                material.vertexColorOnly         = options.vertexColorOnly;
                material.shaderFamily =
                    options.vertexColorOnly ? MaterialShaderFamily::Unlit : MaterialShaderFamily::StandardSurface;
                material.baseColorTexture =
                    cookTextureBinding(imported.baseColorImage, MaterialTextureRole::BaseColor, name);
                if (isDefault && !options.baseColorTextureOverride.empty())
                    material.baseColorTexture = cache.cookTexture(textureInputForPath(options.baseColorTextureOverride),
                                                                  TextureCookRole::BaseColor,
                                                                  "",
                                                                  name,
                                                                  sourcePath,
                                                                  {});
                material.normalTexture = cookTextureBinding(imported.normalImage, MaterialTextureRole::Normal, name);
                material.emissiveTexture =
                    cookTextureBinding(imported.emissiveImage, MaterialTextureRole::Emissive, name);
                material.metallicRoughnessTexture =
                    cookPackedScalarTexture(imported.metallicImage, imported.roughnessImage, true, name);
                material.ambientOcclusionTexture =
                    cookPackedScalarTexture(imported.ambientOcclusionImage, std::nullopt, false, name);
                addMaterialTextureDependencies(material);
                if (material.baseColorTexture.empty())
                    addCookDiagnostic(result,
                                      AssetDiagnosticSeverity::Warning,
                                      "ASSET_COOK_DEFAULT_BASE_COLOR_TEXTURE",
                                      "Cooked material uses the runtime fallback base color texture",
                                      sourcePath);
                result.materials.push_back(std::move(material));
                materialReferences.push_back(reference);
                result.outputs.push_back({CookedAssetOutputType::Material, path, reference});
                return reference;
            };
            for (const auto& material : model.materials)
                cookMaterialAsset(material, false);
            bool unassigned = model.materials.empty();
            for (const auto& primitive : model.meshes.front().primitives)
                unassigned |= !primitive.materialIndex.has_value();
            AssetReference defaultMaterial;
            if (unassigned)
            {
                GtsModelMaterial material;
                material.name = options.vertexColorOnly ? "vertex_color" : "default";
                if (!model.materials.empty())
                    material.name += "_unassigned";
                defaultMaterial = cookMaterialAsset(material, true);
                addCookDiagnostic(result,
                                  AssetDiagnosticSeverity::Warning,
                                  "ASSET_COOK_DEFAULT_MATERIAL",
                                  "Cooker emitted a default material for unassigned primitives",
                                  sourcePath);
            }
            if (result.hasErrors())
            {
                result.outputs.clear();
                return result;
            }

            auto&      mesh      = result.meshes.front();
            const auto path      = outputDirectory / assets::expectedCookedMeshAssetPath(sourcePath).filename();
            const auto reference = referenceForCookedOutput(path);
            mesh.id              = reference.id;
            if (mesh.debugName.empty())
                mesh.debugName = sourceStem;
            std::vector<assets::AppearancePart> parts;
            for (size_t j = 0; j < mesh.submeshes.size(); ++j)
            {
                const auto slot            = model.meshes.front().primitives[j].materialIndex;
                mesh.submeshes[j].material = slot ? materialReferences[*slot] : defaultMaterial;
                addUniqueReference(mesh.dependencies, mesh.submeshes[j].material);
                if (options.appearances != assets::AssetAppearances{})
                {
                    const auto& material = slot ? result.materials[*slot] : result.materials.back();
                    parts.push_back(meshAppearancePart(mesh.submeshes[j], material));
                }
            }
            if (!parts.empty())
            {
                try
                {
                    assets::validateAppearances(parts, options.appearances);
                }
                catch (const std::invalid_argument& error)
                {
                    addCookDiagnostic(
                        result, AssetDiagnosticSeverity::Error, "ASSET_APPEARANCE", error.what(), sourcePath);
                    result.outputs.clear();
                    return result;
                }
            }
            result.outputs.push_back({CookedAssetOutputType::Mesh, path, reference});
        }
        else
        {
            if (collisionMesh)
            {
                const auto path = outputDirectory / assets::expectedCookedCollisionAssetPath(sourcePath).filename();
                const auto reference     = referenceForCookedOutput(path);
                result.meshes.front().id = reference.id;
                result.outputs.push_back({CookedAssetOutputType::Mesh, path, reference});
            }
            const auto path = outputDirectory / assets::expectedCookedModelAssetPath(sourcePath).filename();
            result.outputs.push_back({CookedAssetOutputType::Model, path, referenceForCookedOutput(path)});
        }

        if (options.generateThumbnail)
        {
            const auto           path = outputDirectory / assets::expectedCookedThumbnailPath(sourcePath).filename();
            const auto           reference = referenceForCookedOutput(path);
            TextureCookerOptions settings;
            settings.role    = TextureCookRole::UiColor;
            settings.sampler = defaultSamplerForTextureCookRole(settings.role, settings.generateMipmaps);
            auto cooked      = TextureCooker::cookTexture(
                modelThumbnail(model, collisionMesh, result.visualBounds), reference.id, settings, sourcePath);
            result.diagnostics.insert(result.diagnostics.end(), cooked.diagnostics.begin(), cooked.diagnostics.end());
            if (cooked.hasErrors())
            {
                result.outputs.clear();
                return result;
            }
            result.textures.push_back(std::move(cooked.texture));
            result.outputs.insert(result.outputs.end() - 1, {CookedAssetOutputType::Texture, path, reference});
        }

        // Encode the complete plan before touching the destination. Publish the model entry last.
        // Stage in the destination filesystem; roll back replacements on reported I/O failure.
        // This protects a package from ordinary failures, not concurrent writers or process crashes.
        std::vector<std::vector<uint8_t>> bytes(result.outputs.size());
        for (size_t i = 0; i < result.outputs.size(); ++i)
        {
            std::string error;
            bool        serialized = false;
            const auto& output     = result.outputs[i];
            const auto  encode     = [&](const auto& assets, auto serialize)
            {
                const auto asset = std::ranges::find_if(assets,
                                                        [&](const auto& payload)
                                                        {
                                                            return payload.id == output.reference.id;
                                                        });
                if (asset == assets.end())
                {
                    error = "Missing payload for " + output.path.string();
                    return false;
                }
                return serialize(*asset, bytes[i], &error);
            };
            switch (output.type)
            {
            case CookedAssetOutputType::Mesh:
                serialized = encode(result.meshes, MeshAssetSerializer::serialize);
                break;
            case CookedAssetOutputType::Material:
                serialized = encode(result.materials, MaterialAssetSerializer::serialize);
                break;
            case CookedAssetOutputType::Texture:
                serialized = encode(result.textures, TextureAssetSerializer::serialize);
                break;
            case CookedAssetOutputType::Model:
                try
                {
                    auto  prepared = bundle;
                    auto& visual   = *prepared.model;
                    if (collisionMesh)
                    {
                        visual.meshes.erase(visual.meshes.begin() + *collisionMesh);
                        for (auto& node : visual.nodes)
                        {
                            if (!node.meshIndex)
                                continue;
                            if (*node.meshIndex == *collisionMesh)
                                node.meshIndex.reset();
                            else if (*node.meshIndex > *collisionMesh)
                                --*node.meshIndex;
                        }
                    }
                    prepareCloth(visual, options.cloth);
                    if (options.appearances != assets::AssetAppearances{})
                        assets::validateAppearances(visual.appearanceParts(), options.appearances);
                    bytes[i]   = serializeModelBundle(std::move(prepared), output.reference.id);
                    serialized = true;
                }
                catch (const std::exception& failure)
                {
                    error = failure.what();
                }
                break;
            default:
                break;
            }
            if (!serialized)
            {
                addCookDiagnostic(
                    result, AssetDiagnosticSeverity::Error, "ASSET_COOK_SERIALIZATION", error, sourcePath);
                result.outputs.clear();
                return result;
            }
        }
        if (!options.validateOnly)
            publishCookedFiles(result, sourcePath, bytes);

        return result;
    }

    AssetCookResult GtsModelCooker::cookSourceAsset(const std::filesystem::path& sourcePath,
                                                    const GtsModelCookerOptions& options)
    {
        std::string extension = sourcePath.extension().string();
        std::transform(extension.begin(),
                       extension.end(),
                       extension.begin(),
                       [](unsigned char ch)
                       {
                           return static_cast<char>(std::tolower(ch));
                       });
        if (options.explicitImporter == "obj" || options.explicitImporter == "gltf" ||
            (options.explicitImporter.empty() && (extension == ".obj" || extension == ".gltf" || extension == ".glb")))
        {
            const bool useObj =
                options.explicitImporter == "obj" || (options.explicitImporter.empty() && extension == ".obj");
            const auto      imported = useObj ? GtsObjModelImporter{}.importAsset({sourcePath})
                                              : GtsGltfModelImporter{}.importAsset({sourcePath});
            AssetCookResult result;
            if (imported.succeeded())
                result = cookModelBundle(*imported.bundle(), sourcePath, options);
            for (const auto& diagnostic : imported.diagnostics())
                addCookDiagnostic(result,
                                  diagnostic.severity == GtsModelDiagnosticSeverity::Error
                                      ? AssetDiagnosticSeverity::Error
                                      : AssetDiagnosticSeverity::Warning,
                                  diagnostic.code,
                                  diagnostic.location + ": " + diagnostic.message,
                                  sourcePath);
            return result;
        }

        AssetCookResult result;
        addCookDiagnostic(result,
                          AssetDiagnosticSeverity::Error,
                          "ASSET_IMPORTER_NOT_FOUND",
                          "No canonical model importer or image decoder for source: " + sourcePath.string(),
                          sourcePath);
        return result;
    }
} // namespace gts::rendering
