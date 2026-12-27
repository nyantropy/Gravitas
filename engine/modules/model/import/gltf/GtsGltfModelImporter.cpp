#include "GtsGltfModelImporter.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "GlmConfig.h"

#include <gtc/matrix_transform.hpp>
#include <gtc/quaternion.hpp>

#include "GltfSourceReader.h"
#include "GltfHierarchyImporter.h"
#include "GltfAnimationImporter.h"
#include "GtsAnimationHierarchy.h"
#include "GtsModelImportResult.h"
#include "TextureSampler.h"

namespace
{
    using namespace gts::gltf;
    using Severity = GtsModelDiagnosticSeverity;

    std::vector<glm::vec3>
    readVertexVectors(const SourceDocument& data, const Accessor& accessor, const std::string& location)
    {
        if (accessor.type != "VEC3" || accessor.componentType != 5126 || accessor.normalized)
            throwDecodeError("GLTF_ATTRIBUTE_TYPE", "Expected a VEC3 FLOAT vertex stream", location);
        std::vector<glm::vec3> values(accessor.count);
        for (size_t i = 0; i < accessor.count; ++i)
        {
            for (size_t c = 0; c < 3; ++c)
            {
                const float value = data.readFloatComponent(accessor, i, c);
                if (!std::isfinite(value))
                    throwDecodeError("GLTF_ATTRIBUTE_VALUE", "Attribute contains non-finite data", location);
                values[i][c] = value;
            }
        }
        return values;
    }

} // namespace

GtsModelImportResult GtsGltfModelImporter::importAsset(const GtsModelImportRequest& request) const
{
    std::vector<GtsModelDiagnostic> diagnostics;
    try
    {
        const auto  data = gts::gltf::readGltfSource(request.sourcePath, diagnostics);
        const auto& root = data.root;

        const std::string     supported = "KHR_materials_emissive_strength";
        std::set<std::string> warned;
        for (const auto& value : readArray(root.find("extensionsRequired"), "extensionsRequired"))
        {
            if (!value.isString())
                throwDecodeError("GLTF_SCHEMA", "Extension name must be a string", "extensionsRequired");
            if (value.asString() != supported)
                throwDecodeError("GLTF_REQUIRED_EXTENSION",
                                 "Required extension is not supported: " + value.asString(),
                                 "extensionsRequired");
        }
        const auto warn = [&](const std::string& name, const std::string& location)
        {
            if (name != supported && warned.insert(name).second)
                diagnostics.push_back({Severity::Warning,
                                       "GLTF_OPTIONAL_EXTENSION",
                                       "Optional extension is not represented: " + name,
                                       location});
        };
        for (const auto& value : readArray(root.find("extensionsUsed"), "extensionsUsed"))
        {
            if (!value.isString())
                throwDecodeError("GLTF_SCHEMA", "Extension name must be a string", "extensionsUsed");
            warn(value.asString(), "extensionsUsed");
        }
        std::vector<std::pair<const GtsJsonValue*, std::string>> pending{{&root, "root"}};
        while (!pending.empty())
        {
            const auto [value, location] = pending.back();
            pending.pop_back();
            if (value->isObject())
                for (const auto& [key, child] : value->asObject())
                {
                    if (key == "extras")
                        continue;
                    if (key == "extensions")
                    {
                        requireObject(child, location + ".extensions");
                        for (const auto& [name, extension] : child.asObject())
                        {
                            requireObject(extension, location + ".extensions." + name);
                            warn(name, location + ".extensions");
                        }
                    }
                    else
                        pending.emplace_back(&child, location + "." + key);
                }
            else if (value->isArray())
                for (size_t i = 0; i < value->asArray().size(); ++i)
                    pending.emplace_back(&value->asArray()[i], location + "[" + std::to_string(i) + "]");
        }
        if (!readArray(root.find("cameras"), "cameras").empty())
            diagnostics.push_back({Severity::Warning,
                                   "GLTF_CAMERAS_UNSUPPORTED",
                                   "Camera objects are not part of the model domain",
                                   "cameras"});

        GtsModelAsset model;

        std::vector<uint32_t> imageMapping;
        for (const auto& value : readArray(data.root.find("images"), "images"))
        {
            const auto loc = "images[" + std::to_string(imageMapping.size()) + "]";
            requireObject(value, loc);
            GtsModelImage image;
            image.name     = readStringField(value, "name", loc);
            const auto uri = readStringField(value, "uri", loc);
            if (value.find("uri") && value.find("bufferView"))
                throwDecodeError("GLTF_IMAGE_SOURCE", "Image must select URI or bufferView, not both", loc);
            if (value.find("uri"))
            {
                if (uri.starts_with("data:"))
                {
                    GtsModelEmbeddedImage embedded;
                    embedded.bytes    = decodeDataUri(uri, embedded.mimeType, loc);
                    embedded.mimeType = readStringField(value, "mimeType", loc, embedded.mimeType);
                    image.source      = std::move(embedded);
                }
                else
                {
                    const auto path = resolveExternalPath(data.directory, uri);
                    if (!std::filesystem::exists(path))
                        diagnostics.push_back({Severity::Warning,
                                               "GLTF_IMAGE_MISSING",
                                               "External image does not exist: " + path.string(),
                                               loc});
                    image.source = path;
                }
            }
            else
            {
                GtsModelEmbeddedImage embedded;
                const auto            view = readUnsignedField(value, "bufferView", loc);
                if (view >= data.views.size())
                    throwDecodeError("GLTF_VIEW_REFERENCE", "Invalid bufferView", "bufferViews");
                const auto& bufferView = data.views[view];
                const auto& buffer     = data.buffers[bufferView.buffer];
                embedded.bytes         = {buffer.begin() + bufferView.offset,
                                          buffer.begin() + bufferView.offset + bufferView.length};
                if (data.views[view].stride)
                    throwDecodeError("GLTF_IMAGE_SOURCE", "Image bufferView cannot have a vertex stride", loc);
                embedded.mimeType = readStringField(value, "mimeType", loc);
                if (embedded.mimeType.empty())
                    throwDecodeError("GLTF_IMAGE_SOURCE", "bufferView images require mimeType", loc);
                image.source = std::move(embedded);
            }
            const auto same = [&](const GtsModelImage& other)
            {
                if (other.source.index() != image.source.index())
                    return false;
                if (const auto* path = std::get_if<std::filesystem::path>(&image.source))
                    return *path == std::get<std::filesystem::path>(other.source);
                const auto& a = std::get<GtsModelEmbeddedImage>(image.source);
                const auto& b = std::get<GtsModelEmbeddedImage>(other.source);
                return a.mimeType == b.mimeType && a.bytes == b.bytes;
            };
            const auto found = std::find_if(model.images.begin(), model.images.end(), same);
            imageMapping.push_back(static_cast<uint32_t>(found - model.images.begin()));
            if (found == model.images.end())
                model.images.push_back(std::move(image));
        }

        const auto& textures = readArray(data.root.find("textures"), "textures");
        const auto& samplers = readArray(data.root.find("samplers"), "samplers");
        using gts::rendering::TextureAddressMode;
        using gts::rendering::TextureFilter;
        using gts::rendering::TextureMipmapMode;
        std::vector<gts::rendering::TextureSamplerDesc> sampling(samplers.size());
        for (size_t i = 0; i < samplers.size(); ++i)
        {
            const auto loc = "samplers[" + std::to_string(i) + "]";
            const auto& source = samplers[i];
            requireObject(source, loc);
            auto&      sampler = sampling[i];
            const auto wrap    = [&](const char* key)
            {
                switch (readUnsignedField(source, key, loc, 10497))
                {
                case 10497:
                    return TextureAddressMode::Repeat;
                case 33071:
                    return TextureAddressMode::ClampToEdge;
                case 33648:
                    return TextureAddressMode::MirroredRepeat;
                default:
                    throwDecodeError("GLTF_SAMPLER", "Invalid wrapping mode", loc + "." + key);
                }
            };
            sampler.addressU = wrap("wrapS");
            sampler.addressV = wrap("wrapT");
            if (source.find("magFilter"))
            {
                const auto filter = readUnsignedField(source, "magFilter", loc);
                if (filter != 9728 && filter != 9729)
                    throwDecodeError("GLTF_SAMPLER", "Invalid magnification filter", loc);
                sampler.magFilter = filter == 9728 ? TextureFilter::Nearest : TextureFilter::Linear;
            }
            if (source.find("minFilter"))
            {
                const auto filter = readUnsignedField(source, "minFilter", loc);
                switch (filter)
                {
                case 9728:
                case 9729:
                    sampler.mipmapMode = TextureMipmapMode::Disabled;
                    break;
                case 9984:
                case 9985:
                    sampler.mipmapMode = TextureMipmapMode::Nearest;
                    break;
                case 9986:
                case 9987:
                    sampler.mipmapMode = TextureMipmapMode::Linear;
                    break;
                default:
                    throwDecodeError("GLTF_SAMPLER", "Invalid minification filter", loc);
                }
                sampler.minFilter =
                    filter == 9728 || filter == 9984 || filter == 9986 ? TextureFilter::Nearest : TextureFilter::Linear;
            }
        }
        std::vector<GtsModelImageBinding> textureImages;
        for (const auto& texture : textures)
        {
            const auto loc = "textures[" + std::to_string(textureImages.size()) + "]";
            requireObject(texture, loc);
            const auto source = readUnsignedField(texture, "source", loc);
            if (source >= imageMapping.size())
                throwDecodeError("GLTF_IMAGE_REFERENCE", "Texture source is not a valid image", loc);
            auto& image      = textureImages.emplace_back();
            image.imageIndex = imageMapping[source];
            if (texture.find("sampler"))
            {
                const auto index = readUnsignedField(texture, "sampler", loc);
                if (index >= sampling.size())
                    throwDecodeError("GLTF_SAMPLER", "Invalid sampler index", loc);
                image.sampler = sampling[index];
            }
        }
        const auto binding = [&](const GtsJsonValue* value,
                                 const std::string&  loc) -> std::optional<GtsModelImageBinding>
        {
            if (!value)
                return std::nullopt;
            requireObject(*value, loc);
            const auto index = readUnsignedField(*value, "index", loc);
            if (index >= textureImages.size())
                throwDecodeError("GLTF_TEXTURE_REFERENCE", "Invalid texture index", loc);
            auto image        = textureImages[index];
            image.texCoordSet = readUnsignedField(*value, "texCoord", loc, 0);
            return image;
        };
        for (const auto& value : readArray(data.root.find("materials"), "materials"))
        {
            const auto loc = "materials[" + std::to_string(model.materials.size()) + "]";
            requireObject(value, loc);
            GtsModelMaterial material;
            material.name = readStringField(value, "name", loc);
            // glTF's omitted metallic factor is one, independent of engine defaults.
            material.metallic = 1;
            if (const auto* pbr = value.find("pbrMetallicRoughness"))
            {
                requireObject(*pbr, loc + ".pbrMetallicRoughness");
                if (const auto* factor = pbr->find("baseColorFactor"))
                {
                    const auto components = readFloatVector(*factor, 4, loc + ".baseColorFactor");
                    material.baseColor    = {components[0], components[1], components[2], components[3]};
                }
                material.metallic       = readFloatField(*pbr, "metallicFactor", loc, 1);
                material.roughness      = readFloatField(*pbr, "roughnessFactor", loc, 1);
                material.baseColorImage = binding(pbr->find("baseColorTexture"), loc + ".baseColorTexture");
                if (auto image = binding(pbr->find("metallicRoughnessTexture"), loc + ".metallicRoughnessTexture"))
                {
                    material.metallicImage  = GtsModelScalarImageBinding{*image, GtsModelTextureChannel::Blue};
                    material.roughnessImage = GtsModelScalarImageBinding{*image, GtsModelTextureChannel::Green};
                }
            }
            material.normalImage = binding(value.find("normalTexture"), loc + ".normalTexture");
            if (const auto* normal = value.find("normalTexture"))
                material.normalScale = readFloatField(*normal, "scale", loc, 1);
            if (auto image = binding(value.find("occlusionTexture"), loc + ".occlusionTexture"))
            {
                material.ambientOcclusionImage    = GtsModelScalarImageBinding{*image, GtsModelTextureChannel::Red};
                material.ambientOcclusionStrength = readFloatField(*value.find("occlusionTexture"), "strength", loc, 1);
            }
            material.emissiveImage = binding(value.find("emissiveTexture"), loc + ".emissiveTexture");
            if (const auto* factor = value.find("emissiveFactor"))
            {
                const auto components   = readFloatVector(*factor, 3, loc + ".emissiveFactor");
                material.emissiveFactor = {components[0], components[1], components[2]};
            }
            if (const auto* ext = value.find("extensions"))
                if (const auto* strength = ext->find("KHR_materials_emissive_strength"))
                    material.emissiveStrength = readFloatField(*strength, "emissiveStrength", loc, 1);
            const auto alpha = readStringField(value, "alphaMode", loc, "OPAQUE");
            if (alpha == "MASK")
                material.alphaMode = GtsModelAlphaMode::Mask;
            else if (alpha == "BLEND")
                material.alphaMode = GtsModelAlphaMode::Blend;
            else if (alpha != "OPAQUE")
                throwDecodeError("GLTF_ALPHA_MODE", "Unknown alpha mode", loc);
            material.alphaCutoff = readFloatField(value, "alphaCutoff", loc, 0.5f);
            material.doubleSided = readBooleanField(value, "doubleSided", loc);
            model.materials.push_back(std::move(material));
        }

        std::vector<std::vector<float>> meshWeights;
        for (const auto& value : readArray(data.root.find("meshes"), "meshes"))
        {
            const auto loc = "meshes[" + std::to_string(model.meshes.size()) + "]";
            requireObject(value, loc);
            GtsModelMesh mesh;
            mesh.name              = readStringField(value, "name", loc);
            const auto& primitives = readArray(value.find("primitives"), loc + ".primitives");
            if (primitives.empty())
                throwDecodeError("GLTF_MESH_EMPTY", "Mesh must contain primitives", loc);
            for (const auto& source : primitives)
            {
                const auto ploc = loc + ".primitives[" + std::to_string(mesh.primitives.size()) + "]";
                requireObject(source, ploc);
                if (readUnsignedField(source, "mode", ploc, 4) != 4)
                    throwDecodeError("GLTF_TOPOLOGY_UNSUPPORTED", "This importer supports TRIANGLES only", ploc);
                const auto* attributes = source.find("attributes");
                if (!attributes)
                    throwDecodeError("GLTF_POSITION_REQUIRED", "Primitive requires POSITION", ploc);
                requireObject(*attributes, ploc + ".attributes");
                if (!attributes->find("POSITION"))
                    throwDecodeError("GLTF_POSITION_REQUIRED", "Primitive requires POSITION", ploc);
                GtsModelPrimitive primitive;
                const auto   positionIndex = readUnsignedInteger(*attributes->find("POSITION"), ploc + ".POSITION");
                const size_t count         = data.requireAccessor(positionIndex).count;
                const auto vertexAccessor = [&](const GtsJsonValue& index, const std::string& field) -> const Accessor&
                {
                    const auto& accessor = data.requireAccessor(readUnsignedInteger(index, field));
                    if (accessor.count != count)
                        throwDecodeError("GLTF_ATTRIBUTE_COUNT", "All attribute counts must match POSITION", field);
                    const auto& view = data.views[accessor.view];
                    if ((view.offset + accessor.offset) % 4 || accessor.offset % 4 ||
                        (accessor.count > 1 && accessor.stride % 4))
                        throwDecodeError("GLTF_ATTRIBUTE_ALIGNMENT",
                                         "Vertex attributes must have four-byte element alignment",
                                         field);
                    return accessor;
                };
                std::map<GtsVertexSemantic, std::set<uint32_t>> sets;
                for (const auto& [name, index] : attributes->asObject())
                {
                    const auto        aloc = ploc + ".attributes." + name;
                    if (name == "_CLOTH_ID" || name == "_CLOTH_PIN" || name == "_CLOTH_INFLUENCE")
                    {
                        const auto& accessor = vertexAccessor(index, aloc);
                        if (accessor.type != "SCALAR" || accessor.componentType != 5126 || accessor.normalized)
                            throwDecodeError("GLTF_ATTRIBUTE_TYPE", "Expected a SCALAR FLOAT cloth stream", aloc);
                        if (!primitive.cloth)
                            primitive.cloth.emplace();
                        auto& cloth = *primitive.cloth;
                        for (size_t i = 0; i < count; ++i)
                        {
                            const float value = data.readFloatComponent(accessor, i, 0);
                            if (name == "_CLOTH_ID")
                            {
                                if (!(value >= 0 && value < 16777216 && value == std::floor(value)))
                                    throwDecodeError("GLTF_CLOTH_ID", "Expected a nonnegative 24-bit point ID", aloc);
                                cloth.pointIds.push_back(static_cast<uint32_t>(value));
                            }
                            else if (name == "_CLOTH_PIN")
                                cloth.pins.push_back(value);
                            else
                                cloth.influences.push_back(value);
                        }
                        continue;
                    }
                    GtsVertexSemantic kind;
                    uint32_t          set = 0;
                    if (name == "POSITION")
                        kind = GtsVertexSemantic::Position;
                    else if (name == "NORMAL")
                        kind = GtsVertexSemantic::Normal;
                    else if (name == "TANGENT")
                        kind = GtsVertexSemantic::Tangent;
                    else
                    {
                        bool recognized = false;
                        for (const auto& [prefix, candidateKind] :
                             std::initializer_list<std::pair<std::string, GtsVertexSemantic>>{
                                 {"TEXCOORD_", GtsVertexSemantic::TexCoord},
                                 {"COLOR_", GtsVertexSemantic::Color},
                                 {"JOINTS_", GtsVertexSemantic::Joints},
                                 {"WEIGHTS_", GtsVertexSemantic::Weights}})
                        {
                            if (!name.starts_with(prefix))
                                continue;
                            const auto digits = std::string_view(name).substr(prefix.size());
                            const auto [end, error] =
                                std::from_chars(digits.data(), digits.data() + digits.size(), set);
                            if (digits.empty() || (digits.size() > 1 && digits[0] == '0') || error != std::errc{} ||
                                end != digits.data() + digits.size())
                                throwDecodeError(
                                    "GLTF_ATTRIBUTE_NAME", "Invalid numbered attribute set: " + name, aloc);
                            kind       = candidateKind;
                            recognized = true;
                            break;
                        }
                        if (!recognized)
                            throwDecodeError(
                                "GLTF_ATTRIBUTE_UNSUPPORTED", "Canonical semantic is not available for: " + name, aloc);
                    }
                    if (!sets[kind].insert(set).second)
                        throwDecodeError("GLTF_DUPLICATE_ATTRIBUTE", "Duplicate attribute", aloc);
                    const auto& accessor = vertexAccessor(index, aloc);
                    if (kind == GtsVertexSemantic::Position || kind == GtsVertexSemantic::Normal)
                    {
                        primitive.attributes.push_back({kind, set, readVertexVectors(data, accessor, aloc)});
                        continue;
                    }
                    const bool floating = accessor.componentType == 5126 && !accessor.normalized;
                    const bool normalizedUnsigned =
                        (accessor.componentType == 5121 || accessor.componentType == 5123) && accessor.normalized;
                    const bool   joints     = kind == GtsVertexSemantic::Joints;
                    const bool   color      = kind == GtsVertexSemantic::Color;
                    const size_t components = kind == GtsVertexSemantic::TexCoord ? 2 : 4;
                    if ((accessor.components != components && !(color && accessor.type == "VEC3")) ||
                        (accessor.type != "VEC2" && accessor.type != "VEC3" && accessor.type != "VEC4"))
                        throwDecodeError("GLTF_ATTRIBUTE_TYPE", "Wrong accessor vector type", aloc);
                    if (joints ? (accessor.normalized ||
                                  (accessor.componentType != 5121 && accessor.componentType != 5123))
                               : (kind == GtsVertexSemantic::Tangent ? !floating : !(floating || normalizedUnsigned)))
                        throwDecodeError(
                            "GLTF_ATTRIBUTE_ENCODING", "Unsupported component type/normalization for semantic", aloc);
                    GtsVertexAttribute result;
                    result.semantic = kind;
                    result.setIndex = set;
                    if (joints)
                    {
                        std::vector<glm::uvec4> values(accessor.count);
                        for (size_t i = 0; i < accessor.count; ++i)
                            for (size_t c = 0; c < 4; ++c)
                                values[i][c] = data.readUnsignedComponent(accessor, i, c);
                        result.values = std::move(values);
                    }
                    else
                    {
                        const auto read = [&](size_t i, size_t c)
                        {
                            const float value = data.readFloatComponent(accessor, i, c);
                            if (!std::isfinite(value))
                                throwDecodeError("GLTF_ATTRIBUTE_VALUE", "Attribute contains non-finite data", aloc);
                            if ((color || kind == GtsVertexSemantic::Weights) && (value < 0 || value > 1))
                                throwDecodeError("GLTF_ATTRIBUTE_VALUE", "Colors/weights must be in [0,1]", aloc);
                            return value;
                        };
                        if (kind == GtsVertexSemantic::TexCoord)
                        {
                            // glTF and the renderer both sample images from the top left.
                            std::vector<glm::vec2> values(accessor.count);
                            for (size_t i = 0; i < accessor.count; ++i)
                                values[i] = {read(i, 0), read(i, 1)};
                            result.values = std::move(values);
                        }
                        else
                        {
                            std::vector<glm::vec4> values(accessor.count);
                            for (size_t i = 0; i < accessor.count; ++i)
                            {
                                values[i] = {
                                    read(i, 0), read(i, 1), read(i, 2), accessor.components == 3 ? 1 : read(i, 3)};
                                if (kind == GtsVertexSemantic::Tangent && values[i].w != 1 && values[i].w != -1)
                                    throwDecodeError("GLTF_TANGENT_W", "Tangent handedness must be +1 or -1", aloc);
                            }
                            result.values = std::move(values);
                        }
                    }
                    primitive.attributes.push_back(std::move(result));
                }
                for (const auto& [kind, indices] : sets)
                {
                    uint32_t expected = 0;
                    for (const auto index : indices)
                        if (index != expected++)
                            throwDecodeError("GLTF_ATTRIBUTE_SETS",
                                             "Numbered semantic sets must start at zero and be consecutive",
                                             ploc);
                }
                if (sets[GtsVertexSemantic::Joints] != sets[GtsVertexSemantic::Weights])
                    throwDecodeError("GLTF_INFLUENCE_PAIR", "Each JOINTS set must have a matching WEIGHTS set", ploc);
                std::sort(primitive.attributes.begin(),
                          primitive.attributes.end(),
                          [](const auto& a, const auto& b)
                          {
                              return std::pair(a.semantic, a.setIndex) < std::pair(b.semantic, b.setIndex);
                          });
                if (const auto* indices = source.find("indices"))
                {
                    const auto& accessor = data.requireAccessor(readUnsignedInteger(*indices, ploc + ".indices"));
                    if (accessor.type != "SCALAR" || accessor.normalized || data.views[accessor.view].stride ||
                        (accessor.componentType != 5121 && accessor.componentType != 5123 &&
                         accessor.componentType != 5125))
                        throwDecodeError("GLTF_INDEX_TYPE",
                                         "Indices require a tightly packed, non-normalized unsigned SCALAR accessor",
                                         ploc);
                    const uint32_t restart = accessor.componentType == 5121   ? 255
                                             : accessor.componentType == 5123 ? 65535
                                                                              : UINT32_MAX;
                    primitive.indices.reserve(accessor.count);
                    for (size_t i = 0; i < accessor.count; ++i)
                    {
                        const auto index = data.readUnsignedComponent(accessor, i);
                        if (index >= count || index == restart)
                            throwDecodeError(
                                "GLTF_INDEX_RANGE", "Index is out of range or a reserved restart value", ploc);
                        primitive.indices.push_back(index);
                    }
                }
                else
                {
                    primitive.indices.resize(count);
                    std::iota(primitive.indices.begin(), primitive.indices.end(), 0u);
                }
                if (source.find("material"))
                {
                    primitive.materialIndex = readUnsignedField(source, "material", ploc);
                    if (*primitive.materialIndex >= model.materials.size())
                        throwDecodeError("GLTF_MATERIAL_REFERENCE", "Invalid primitive material index", ploc);
                }
                const auto& targets = readArray(source.find("targets"), ploc + ".targets");
                if (source.find("targets") && targets.empty())
                    throwDecodeError("GLTF_MORPH_EMPTY", "Expected at least one morph target", ploc + ".targets");
                for (const auto& target : targets)
                {
                    const auto field = ploc + ".targets[" + std::to_string(primitive.morphTargets.size()) + "]";
                    requireObject(target, field);
                    auto& morph = primitive.morphTargets.emplace_back();
                    for (const auto& [name, index] : target.asObject())
                    {
                        const auto stream = field + "." + name;
                        if (name != "POSITION" && name != "NORMAL")
                            throwDecodeError(
                                "GLTF_MORPH_ATTRIBUTE_UNSUPPORTED", "Unsupported morph attribute: " + name, stream);
                        auto& deltas = name == "POSITION" ? morph.positionDeltas : morph.normalDeltas;
                        deltas       = readVertexVectors(data, vertexAccessor(index, stream), stream);
                    }
                }
                mesh.primitives.push_back(std::move(primitive));
            }
            const auto targetCount = mesh.primitives.front().morphTargets.size();
            if (const auto* weights = value.find("weights"))
            {
                if (!targetCount)
                    throwDecodeError("GLTF_MORPH_TARGET_REQUIRED", "Mesh weights require morph targets", loc);
                meshWeights.push_back(readFloatVector(*weights, targetCount, loc + ".weights"));
            }
            else
                meshWeights.emplace_back(targetCount, 0.0f);
            model.meshes.push_back(std::move(mesh));
        }
        // resolve the source default here; downstream defaults are not glTF defaults
        std::optional<uint32_t> defaultMaterial;
        for (auto& mesh : model.meshes)
            for (auto& primitive : mesh.primitives)
                if (!primitive.materialIndex)
                {
                    if (!defaultMaterial)
                    {
                        defaultMaterial = static_cast<uint32_t>(model.materials.size());
                        GtsModelMaterial material;
                        material.name     = "default";
                        material.metallic = 1;
                        model.materials.push_back(std::move(material));
                    }
                    primitive.materialIndex = defaultMaterial;
                }

        const auto&                            sourceNodes = readArray(data.root.find("nodes"), "nodes");
        std::vector<uint32_t>                  parents(sourceNodes.size(), 0);
        std::vector<uint32_t>                  nodeSkins(sourceNodes.size(), UINT32_MAX);
        std::vector<GtsAnimationNode>          animationNodes(sourceNodes.size());
        for (size_t i = 0; i < sourceNodes.size(); ++i)
        {
            const auto  loc   = "nodes[" + std::to_string(i) + "]";
            const auto& value = sourceNodes[i];
            requireObject(value, loc);
            if (value.find("skin"))
            {
                const auto index = readUnsignedField(value, "skin", loc);
                if (index >= readArray(data.root.find("skins"), "skins").size())
                    throwDecodeError("GLTF_SKIN_REFERENCE", "Invalid skin index", loc);
                if (!value.find("mesh"))
                    throwDecodeError("GLTF_SKIN_MESH_REQUIRED", "A node selecting a skin must also select a mesh", loc);
                nodeSkins[i] = index;
            }
            if (value.find("camera"))
            {
                if (readUnsignedField(value, "camera", loc) >= readArray(data.root.find("cameras"), "cameras").size())
                    throwDecodeError("GLTF_CAMERA_REFERENCE", "Invalid camera index", loc);
            }
            GtsModelNode node;
            node.name = readStringField(value, "name", loc);
            if (value.find("mesh"))
            {
                node.meshIndex = readUnsignedField(value, "mesh", loc);
                if (*node.meshIndex >= model.meshes.size())
                    throwDecodeError("GLTF_MESH_REFERENCE", "Invalid node mesh index", loc);
            }
            auto& animated = animationNodes[i];
            if (const auto* weights = value.find("weights"))
            {
                if (!node.meshIndex || meshWeights[*node.meshIndex].empty())
                    throwDecodeError(
                        "GLTF_MORPH_TARGET_REQUIRED", "Node weights require a mesh with morph targets", loc);
                animated.defaultMorphWeights =
                    readFloatVector(*weights, meshWeights[*node.meshIndex].size(), loc + ".weights");
            }
            else if (node.meshIndex)
                animated.defaultMorphWeights = meshWeights[*node.meshIndex];
            if (const auto* matrix = value.find("matrix"))
            {
                if (value.find("translation") || value.find("rotation") || value.find("scale"))
                    throwDecodeError("GLTF_NODE_TRANSFORM", "Node cannot author both matrix and TRS", loc);
                const auto components = readFloatVector(*matrix, 16, loc + ".matrix");
                for (size_t c = 0; c < 4; ++c)
                    for (size_t r = 0; r < 4; ++r)
                        node.localTransform[c][r] = components[c * 4 + r];
                if (node.localTransform[0][3] != 0 || node.localTransform[1][3] != 0 ||
                    node.localTransform[2][3] != 0 || node.localTransform[3][3] != 1)
                    throwDecodeError("GLTF_NODE_TRANSFORM", "Node matrix must be affine", loc);
                animated.defaultLocalTransform = node.localTransform;
            }
            else
            {
                glm::vec3 translation(0), scale(1);
                glm::vec4 rotation(0, 0, 0, 1);
                if (const auto* field = value.find("translation"))
                {
                    const auto values = readFloatVector(*field, 3, loc + ".translation");
                    translation       = {values[0], values[1], values[2]};
                }
                if (const auto* field = value.find("scale"))
                {
                    const auto values = readFloatVector(*field, 3, loc + ".scale");
                    scale             = {values[0], values[1], values[2]};
                }
                if (const auto* field = value.find("rotation"))
                {
                    const auto values = readFloatVector(*field, 4, loc + ".rotation");
                    rotation          = {values[0], values[1], values[2], values[3]};
                    if (std::abs(glm::dot(rotation, rotation) - 1) > 0.0001f)
                        throwDecodeError("GLTF_NODE_TRANSFORM", "Rotation quaternion must have unit length", loc);
                }
                animated.defaultLocalTransform =
                    GtsNodeTrs{translation, glm::quat(rotation.w, rotation.x, rotation.y, rotation.z), scale};
                node.localTransform = glm::translate(glm::mat4(1), translation) *
                                      glm::mat4_cast(glm::quat(rotation.w, rotation.x, rotation.y, rotation.z)) *
                                      glm::scale(glm::mat4(1), scale);
            }
            for (const auto& child : readArray(value.find("children"), loc + ".children"))
            {
                const auto index = readUnsignedInteger(child, loc + ".children");
                if (index >= sourceNodes.size())
                    throwDecodeError("GLTF_CHILD_REFERENCE", "Invalid child index", loc);
                if (++parents[index] != 1)
                    throwDecodeError("GLTF_MULTIPLE_PARENT", "Duplicate child or multiple parents", loc);
                node.children.push_back(index);
            }
            for (size_t column = 0; column < 4; ++column)
                for (size_t row = 0; row < 4; ++row)
                    if (!std::isfinite(node.localTransform[column][row]))
                        throwDecodeError("GLTF_NODE_TRANSFORM", "Transform composition overflowed", loc);
            model.nodes.push_back(std::move(node));
        }
        std::vector<uint32_t> forestRoots;
        for (uint32_t i = 0; i < parents.size(); ++i)
            if (!parents[i])
                forestRoots.push_back(i);
        const auto reachable = [&](const std::vector<uint32_t>& roots)
        {
            std::vector<bool> visited(model.nodes.size(), false);
            auto              pending = roots;
            while (!pending.empty())
            {
                const auto index = pending.back();
                pending.pop_back();
                if (visited[index])
                    throwDecodeError("GLTF_NODE_CYCLE", "Repeated node in hierarchy", "nodes");
                visited[index] = true;
                pending.insert(pending.end(), model.nodes[index].children.begin(), model.nodes[index].children.end());
            }
            return visited;
        };
        const auto forest = reachable(forestRoots);
        if (std::find(forest.begin(), forest.end(), false) != forest.end())
            throwDecodeError("GLTF_NODE_CYCLE", "Node hierarchy contains a cycle", "nodes");
        const auto&                        scenes = readArray(data.root.find("scenes"), "scenes");
        std::vector<std::vector<uint32_t>> sceneRoots;
        for (const auto& scene : scenes)
        {
            requireObject(scene, "scenes");
            std::vector<uint32_t> roots;
            std::set<uint32_t>    seen;
            for (const auto& value : readArray(scene.find("nodes"), "scenes.nodes"))
            {
                const auto index = readUnsignedInteger(value, "scenes.nodes");
                if (index >= model.nodes.size() || parents[index] || !seen.insert(index).second)
                    throwDecodeError(
                        "GLTF_SCENE_ROOT", "Scene roots must be unique, valid, parentless nodes", "scenes");
                roots.push_back(index);
            }
            sceneRoots.push_back(std::move(roots));
        }
        std::vector<uint32_t> roots = forestRoots;
        if (data.root.find("scene") || !scenes.empty())
        {
            const auto selected = readUnsignedField(data.root, "scene", "root", 0);
            if (selected >= scenes.size())
                throwDecodeError("GLTF_SCENE_REFERENCE", "Invalid default scene", "scene");
            if (!data.root.find("scene"))
                diagnostics.push_back(
                    {Severity::Warning, "GLTF_SCENE_DEFAULT", "No default scene; selecting scene 0", "scenes[0]"});
            roots = sceneRoots[selected];
        }
        else if (!model.nodes.empty())
            diagnostics.push_back({Severity::Warning,
                                   "GLTF_SCENE_LIBRARY",
                                   "No scenes; preserving all node trees as a model library",
                                   "nodes"});
        const auto                active = reachable(roots);
        auto extracted = importHierarchiesAndSkins(data, model, animationNodes, nodeSkins, active, diagnostics);
        std::vector<uint32_t>     mapping(model.nodes.size(), UINT32_MAX);
        std::vector<GtsModelNode> selected;
        for (uint32_t i = 0; i < model.nodes.size(); ++i)
            if (active[i])
            {
                mapping[i] = static_cast<uint32_t>(selected.size());
                selected.push_back(std::move(model.nodes[i]));
            }
        if (selected.size() != model.nodes.size())
            diagnostics.push_back(
                {Severity::Warning,
                 "GLTF_SCENE_NODES_EXCLUDED",
                 "Nodes outside the selected scene are excluded; meshes/materials remain a shared library",
                 "nodes"});
        for (auto& node : selected)
            for (auto& child : node.children)
                child = mapping[child];
        for (const auto root : roots)
            model.rootNodes.push_back(mapping[root]);
        for (auto& use : model.hierarchyUses)
            for (auto& nodeIndex : use.modelNodeIndices)
                nodeIndex = mapping[nodeIndex];
        model.nodes = std::move(selected);

        auto clips = gts::gltf::importAnimations(data, extracted);
        return GtsModelImportResult::success(
            GtsModelImportBundle{std::move(model), std::move(extracted.hierarchies), std::move(clips)},
            std::move(diagnostics));
    }
    catch (const gts::gltf::DecodeError& error)
    {
        diagnostics.push_back(error.diagnostic);
    }
    catch (const std::filesystem::filesystem_error& error)
    {
        diagnostics.push_back({Severity::Error, "GLTF_IO", error.what(), request.sourcePath.string()});
    }
    return GtsModelImportResult::failure(std::move(diagnostics));
}
