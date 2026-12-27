#include "GtsModelValidation.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "GtsModelAsset.h"
#include "GtsSkinBindingValidation.h"
#include "GtsHierarchyValidation.h"
#include "GtsAnimationHierarchy.h"
#include "GtsModelValidationMath.h"

using namespace gts::model::validation_detail;

namespace
{
    void addError(GtsModelValidationResult& result, std::string code, std::string message, std::string location)
    {
        result.diagnostics.push_back(
            {GtsModelDiagnosticSeverity::Error, std::move(code), std::move(message), std::move(location)});
    }

    template <class Validation>
    void appendErrors(const Validation& validation, const std::string& location, GtsModelValidationResult& result)
    {
        for (const auto& error : validation.diagnostics)
            result.diagnostics.push_back(
                {GtsModelDiagnosticSeverity::Error, error.code, error.message, location + "." + error.location});
    }

    struct InfluenceSet
    {
        const GtsVertexAttribute* joints  = nullptr;
        const GtsVertexAttribute* weights = nullptr;
    };

    void validatePrimitiveSkin(const GtsModelPrimitive&  primitive,
                               const GtsSkinBinding&     binding,
                               const std::string&        location,
                               GtsModelValidationResult& result)
    {
        std::map<uint32_t, InfluenceSet> sets;
        const size_t                     vertexCount = primitive.positions().size();
        bool                             readable    = true;
        for (const auto& attribute : primitive.attributes)
        {
            if (attribute.semantic != GtsVertexSemantic::Joints && attribute.semantic != GtsVertexSemantic::Weights)
                continue;
            auto& set   = sets[attribute.setIndex];
            auto& entry = attribute.semantic == GtsVertexSemantic::Joints ? set.joints : set.weights;
            if (entry)
                readable = false; // generic validation reports duplicate keys
            entry = &attribute;
        }
        if (sets.empty())
        {
            addError(result,
                     "MODEL_SKIN_INFLUENCES_REQUIRED",
                     "A bound primitive requires paired Joints/Weights streams.",
                     location);
            return;
        }
        for (const auto& [index, set] : sets)
        {
            if (!set.joints || !set.weights)
            {
                addError(result,
                         "MODEL_SKIN_SET_UNPAIRED",
                         "Joints and Weights must both exist for set " + std::to_string(index) + ".",
                         location + ".influences[" + std::to_string(index) + "]");
                readable = false;
                continue;
            }
            const auto* joints  = std::get_if<std::vector<glm::uvec4>>(&set.joints->values);
            const auto* weights = std::get_if<std::vector<glm::vec4>>(&set.weights->values);
            // types/counts belong to generic primitive validation, while we guard access
            // here without repeating those diagnostics for every node use
            if (!joints || !weights || joints->size() != vertexCount || weights->size() != vertexCount)
                readable = false;
        }
        if (!readable || vertexCount == 0)
            return;

        for (size_t vertex = 0; vertex < vertexCount; ++vertex)
        {
            double total         = 0;
            bool   usableWeights = true;
            for (const auto& [index, set] : sets)
            {
                const auto& joints  = std::get<std::vector<glm::uvec4>>(set.joints->values)[vertex];
                const auto& weights = std::get<std::vector<glm::vec4>>(set.weights->values)[vertex];
                for (glm::length_t component = 0; component < 4; ++component)
                {
                    const auto suffix = "[" + std::to_string(index) + "][" + std::to_string(vertex) + "][" +
                                        std::to_string(component) + "]";
                    if (joints[component] >= binding.joints.size())
                        addError(result,
                                 "MODEL_SKIN_SLOT_OUT_OF_RANGE",
                                 "Skin slot " + std::to_string(joints[component]) + " exceeds binding slot count " +
                                     std::to_string(binding.joints.size()) + ".",
                                 location + ".Joints" + suffix);
                    if (!std::isfinite(weights[component]))
                        usableWeights = false; // generic validation reports nonfinite data
                    else if (weights[component] < 0)
                    {
                        addError(result,
                                 "MODEL_SKIN_WEIGHT_NEGATIVE",
                                 "Skin weights must be nonnegative.",
                                 location + ".Weights" + suffix);
                        usableWeights = false;
                    }
                    total += static_cast<double>(weights[component]);
                }
            }
            if (!usableWeights)
                continue;
            const auto vertexLocation = location + ".vertices[" + std::to_string(vertex) + "].skinWeightTotal";
            if (total <= 0)
                addError(result, "MODEL_SKIN_WEIGHT_ZERO", "Total skin weight must be positive.", vertexLocation);
            else if (std::abs(total - 1.0) > GtsModelSkinWeightSumTolerance)
                addError(result,
                         "MODEL_SKIN_WEIGHT_SUM",
                         "Total skin weight across all sets must be within 1e-4 of one; got " + std::to_string(total) +
                             ".",
                         vertexLocation);
        }
    }

    template <class Visitor> void visitMaterialImages(const GtsModelMaterial& material, Visitor visitor)
    {
        if (material.baseColorImage)
        {
            visitor(*material.baseColorImage, "baseColorImage");
        }
        if (material.metallicImage)
        {
            visitor(material.metallicImage->image, "metallicImage");
        }
        if (material.roughnessImage)
        {
            visitor(material.roughnessImage->image, "roughnessImage");
        }
        if (material.normalImage)
        {
            visitor(*material.normalImage, "normalImage");
        }
        if (material.ambientOcclusionImage)
        {
            visitor(material.ambientOcclusionImage->image, "ambientOcclusionImage");
        }
        if (material.emissiveImage)
        {
            visitor(*material.emissiveImage, "emissiveImage");
        }
    }

    void
    validateMaterial(const GtsModelMaterial& material, const std::string& location, GtsModelValidationResult& result)
    {
        visitMaterialImages(material,
                            [&](const GtsModelImageBinding& binding, const char* field)
                            {
                                if (!binding.sampler.valid())
                                    addError(result,
                                             "MODEL_SAMPLER_INVALID",
                                             "Invalid image sampler.",
                                             location + "." + field);
                                if (binding.imageIndex == GtsModelImageBinding::InvalidImageIndex)
                                {
                                    addError(result,
                                             "MODEL_IMAGE_OUT_OF_RANGE",
                                             "Image binding requires an initialized image index.",
                                             location + "." + field);
                                }
                            });
        const auto checkFactor = [&](float value, float minimum, float maximum, const std::string& field)
        {
            if (!std::isfinite(value))
            {
                addError(result, "MODEL_MATERIAL_NONFINITE", "Material factor must be finite.", location + "." + field);
            }
            else if (value < minimum || value > maximum)
            {
                addError(result,
                         "MODEL_MATERIAL_RANGE",
                         "Material factor is outside its semantic range.",
                         location + "." + field);
            }
        };
        const float maximum = std::numeric_limits<float>::max();
        for (glm::length_t i = 0; i < 4; ++i)
        {
            checkFactor(material.baseColor[i], 0.0f, 1.0f, "baseColor[" + std::to_string(i) + "]");
        }
        for (glm::length_t i = 0; i < 3; ++i)
        {
            checkFactor(material.emissiveFactor[i], 0.0f, maximum, "emissiveFactor[" + std::to_string(i) + "]");
        }
        checkFactor(material.metallic, 0.0f, 1.0f, "metallic");
        checkFactor(material.roughness, 0.0f, 1.0f, "roughness");
        checkFactor(material.emissiveStrength, 0.0f, maximum, "emissiveStrength");
        checkFactor(material.normalScale, -maximum, maximum, "normalScale");
        checkFactor(material.ambientOcclusionStrength, 0.0f, 1.0f, "ambientOcclusionStrength");
        checkFactor(material.alphaCutoff, 0.0f, 1.0f, "alphaCutoff");

        switch (material.alphaMode)
        {
        case GtsModelAlphaMode::Opaque:
        case GtsModelAlphaMode::Mask:
        case GtsModelAlphaMode::Blend:
            break;
        default:
            addError(result, "MODEL_ALPHA_MODE_INVALID", "Unknown material alpha mode.", location + ".alphaMode");
        }
        const auto checkChannel = [&](const std::optional<GtsModelScalarImageBinding>& binding, const char* field)
        {
            if (!binding)
            {
                return;
            }
            switch (binding->channel)
            {
            case GtsModelTextureChannel::Red:
            case GtsModelTextureChannel::Green:
            case GtsModelTextureChannel::Blue:
            case GtsModelTextureChannel::Alpha:
                return;
            }
            addError(
                result, "MODEL_TEXTURE_CHANNEL_INVALID", "Unknown scalar texture channel.", location + "." + field);
        };
        if (material.metallicImage && material.roughnessImage &&
            material.metallicImage->image.sampler != material.roughnessImage->image.sampler)
            addError(result,
                     "MODEL_SAMPLER_CONFLICT",
                     "Packed metallic and roughness channels require the same sampler.",
                     location);
        checkChannel(material.metallicImage, "metallicImage");
        checkChannel(material.roughnessImage, "roughnessImage");
        checkChannel(material.ambientOcclusionImage, "ambientOcclusionImage");
    }

    void
    validatePrimitive(const GtsModelPrimitive& primitive, const std::string& location, GtsModelValidationResult& result)
    {
        const size_t vertexCount = primitive.positions().size();
        if (vertexCount == 0)
        {
            addError(
                result, "MODEL_POSITION_REQUIRED", "A primitive requires nonempty Position[0] vec3 data.", location);
        }

        if (primitive.cloth)
        {
            const auto& cloth       = *primitive.cloth;
            const auto  validWeight = [](float weight)
            {
                return weight >= 0 && weight <= 1;
            };
            const bool simulation = cloth.pointIds.size() == vertexCount && cloth.pins.size() == vertexCount &&
                                    cloth.influences.empty() && primitive.morphTargets.empty();
            const bool garment = cloth.influences.size() == vertexCount && cloth.pointIds.empty() && cloth.pins.empty();
            if ((!simulation && !garment) || !std::ranges::all_of(cloth.pins, validWeight) ||
                !std::ranges::all_of(cloth.influences, validWeight))
                addError(result,
                         "MODEL_CLOTH_ATTRIBUTES",
                         "Expected point IDs and pins on a morph-free simulation mesh or garment influences, with "
                         "weights in [0,1].",
                         location);
        }

        std::set<std::pair<GtsVertexSemantic, uint32_t>> keys;
        for (size_t i = 0; i < primitive.attributes.size(); ++i)
        {
            const GtsVertexAttribute& attribute         = primitive.attributes[i];
            const std::string         attributeLocation = location + ".attributes[" + std::to_string(i) + "]";
            if (!keys.emplace(attribute.semantic, attribute.setIndex).second)
            {
                addError(
                    result, "MODEL_ATTRIBUTE_DUPLICATE", "Semantic and set index must be unique.", attributeLocation);
            }
            bool canonicalType = false;
            switch (attribute.semantic)
            {
            case GtsVertexSemantic::Position:
            case GtsVertexSemantic::Normal:
                canonicalType = std::holds_alternative<std::vector<glm::vec3>>(attribute.values);
                break;
            case GtsVertexSemantic::TexCoord:
                canonicalType = std::holds_alternative<std::vector<glm::vec2>>(attribute.values);
                break;
            case GtsVertexSemantic::Tangent:
            case GtsVertexSemantic::Color:
            case GtsVertexSemantic::Weights:
                canonicalType = std::holds_alternative<std::vector<glm::vec4>>(attribute.values);
                break;
            case GtsVertexSemantic::Joints:
                canonicalType = std::holds_alternative<std::vector<glm::uvec4>>(attribute.values);
                break;
            }
            if (!canonicalType)
            {
                addError(result,
                         "MODEL_ATTRIBUTE_TYPE",
                         "Attribute does not have its semantic's canonical type.",
                         attributeLocation);
                continue;
            }
            std::visit(
                [&](const auto& values)
                {
                    if (values.empty() || values.size() != vertexCount)
                    {
                        addError(result,
                                 "MODEL_ATTRIBUTE_COUNT",
                                 "Present streams must be nonempty and match Position[0].",
                                 attributeLocation);
                    }
                    for (const auto& value : values)
                    {
                        if (!hasFiniteComponents(value))
                        {
                            addError(result,
                                     "MODEL_ATTRIBUTE_NONFINITE",
                                     "Attribute contains a nonfinite value.",
                                     attributeLocation);
                            return;
                        }
                    }
                },
                attribute.values);
        }

        const auto validateDeltas = [&](const std::vector<glm::vec3>& deltas, const std::string& field)
        {
            if (deltas.empty())
                return;
            if (deltas.size() != vertexCount)
                addError(result, "MODEL_MORPH_VERTEX_COUNT", "Morph deltas must match Position[0].", field);
            for (const auto& delta : deltas)
            {
                if (!hasFiniteComponents(delta))
                {
                    addError(result, "MODEL_MORPH_NONFINITE", "Morph deltas must be finite.", field);
                    break;
                }
            }
        };
        for (size_t i = 0; i < primitive.morphTargets.size(); ++i)
        {
            const auto& target = primitive.morphTargets[i];
            const auto  field  = location + ".morphTargets[" + std::to_string(i) + "]";
            if (target.positionDeltas.empty() && target.normalDeltas.empty())
                addError(result, "MODEL_MORPH_EMPTY", "A morph target requires position or normal deltas.", field);
            if (!target.normalDeltas.empty() && !keys.contains({GtsVertexSemantic::Normal, 0}))
                addError(result, "MODEL_MORPH_NORMAL_REQUIRED", "Normal deltas require Normal[0].", field);
            validateDeltas(target.positionDeltas, field + ".positionDeltas");
            validateDeltas(target.normalDeltas, field + ".normalDeltas");
        }

        for (uint32_t index : primitive.indices)
        {
            if (index >= vertexCount)
            {
                addError(result, "MODEL_INDEX_OUT_OF_RANGE", "Index does not reference a vertex.", location);
                break;
            }
        }

        const size_t elementCount = primitive.indices.empty() ? vertexCount : primitive.indices.size();
        size_t       groupSize    = 1;
        switch (primitive.topology)
        {
        case GtsModelPrimitiveTopology::Points:
            break;
        case GtsModelPrimitiveTopology::Lines:
            groupSize = 2;
            break;
        case GtsModelPrimitiveTopology::Triangles:
            groupSize = 3;
            break;
        default:
            addError(result, "MODEL_TOPOLOGY_INVALID", "Unknown primitive topology.", location);
            return;
        }
        if (elementCount % groupSize != 0)
        {
            addError(
                result, "MODEL_TOPOLOGY_COUNT", "Element count does not form complete primitive groups.", location);
        }
    }
} // namespace

GtsModelValidationResult validateGtsModelPrimitive(const GtsModelPrimitive& primitive)
{
    GtsModelValidationResult result;
    validatePrimitive(primitive, "primitive", result);
    return result;
}

GtsModelValidationResult validateGtsModelMorphLayout(const GtsModelMesh& mesh)
{
    GtsModelValidationResult result;
    for (size_t i = 1; i < mesh.primitives.size(); ++i)
        if (mesh.primitives[i].morphTargets.size() != mesh.primitives.front().morphTargets.size())
            addError(result,
                     "MODEL_MORPH_TARGET_COUNT",
                     "All primitives in a mesh must share the same morph target count.",
                     "primitives[" + std::to_string(i) + "].morphTargets");
    return result;
}

GtsModelValidationResult validateGtsModelAsset(const GtsModelAsset& asset)
{
    GtsModelValidationResult result;
    for (size_t i = 0; i < asset.images.size(); ++i)
    {
        const auto&       source   = asset.images[i].source;
        const std::string location = "images[" + std::to_string(i) + "]";
        if (const auto* path = std::get_if<std::filesystem::path>(&source))
        {
            if (path->empty() || !path->is_absolute())
            {
                addError(
                    result, "MODEL_IMAGE_PATH_INVALID", "External image requires an absolute source path.", location);
            }
        }
        else if (const auto* embedded = std::get_if<GtsModelEmbeddedImage>(&source))
        {
            if (embedded->bytes.empty())
            {
                addError(result, "MODEL_IMAGE_BYTES_REQUIRED", "Embedded image requires encoded bytes.", location);
            }
        }
        else
        {
            addError(result, "MODEL_IMAGE_SOURCE_INVALID", "Image requires a source.", location);
        }
    }
    for (size_t i = 0; i < asset.materials.size(); ++i)
    {
        const GtsModelMaterial& material = asset.materials[i];
        const std::string       location = "materials[" + std::to_string(i) + "]";
        validateMaterial(material, location, result);
        visitMaterialImages(material,
                            [&](const GtsModelImageBinding& binding, const char* field)
                            {
                                if (binding.imageIndex != GtsModelImageBinding::InvalidImageIndex &&
                                    binding.imageIndex >= asset.images.size())
                                {
                                    addError(result,
                                             "MODEL_IMAGE_OUT_OF_RANGE",
                                             "Binding must reference a model image.",
                                             location + "." + field);
                                }
                            });
    }
    for (size_t meshIndex = 0; meshIndex < asset.meshes.size(); ++meshIndex)
    {
        const GtsModelMesh& mesh = asset.meshes[meshIndex];
        const auto          meshLocation = "meshes[" + std::to_string(meshIndex) + "]";
        appendErrors(validateGtsModelMorphLayout(mesh), meshLocation, result);
        for (size_t primitiveIndex = 0; primitiveIndex < mesh.primitives.size(); ++primitiveIndex)
        {
            const GtsModelPrimitive& primitive = mesh.primitives[primitiveIndex];
            const auto               location  = meshLocation + ".primitives[" + std::to_string(primitiveIndex) + "]";
            validatePrimitive(primitive, location, result);
            if (primitive.materialIndex && *primitive.materialIndex >= asset.materials.size())
            {
                addError(result,
                         "MODEL_MATERIAL_OUT_OF_RANGE",
                         "Material index does not reference a model material.",
                         location);
            }
            else if (primitive.materialIndex)
            {
                visitMaterialImages(asset.materials[*primitive.materialIndex],
                                    [&](const GtsModelImageBinding& binding, const char* field)
                                    {
                                        const bool hasTexCoords =
                                            std::any_of(primitive.attributes.begin(),
                                                        primitive.attributes.end(),
                                                        [&](const GtsVertexAttribute& attribute)
                                                        {
                                                            return attribute.semantic == GtsVertexSemantic::TexCoord &&
                                                                   attribute.setIndex == binding.texCoordSet;
                                                        });
                                        if (!hasTexCoords)
                                        {
                                            addError(result,
                                                     "MODEL_TEXCOORD_REQUIRED",
                                                     "Material image binding requires TexCoord[" +
                                                         std::to_string(binding.texCoordSet) + "] on this primitive.",
                                                     location + ".material." + field);
                                        }
                                    });
            }
        }
    }

    // internal phase of validateGtsModelAsset; generic primitive validation runs first
    std::vector<bool> validUses(asset.hierarchyUses.size(), false);
    std::vector<bool> mappedMorphs(asset.nodes.size(), false);
    const auto        morphCount = [&](const GtsModelNode& node) -> size_t
    {
        if (!node.meshIndex || *node.meshIndex >= asset.meshes.size())
            return 0;
        const auto& primitives = asset.meshes[*node.meshIndex].primitives;
        return primitives.empty() ? 0 : primitives.front().morphTargets.size();
    };
    for (size_t i = 0; i < asset.hierarchyUses.size(); ++i)
    {
        const auto& use      = asset.hierarchyUses[i];
        const auto  location = "hierarchyUses[" + std::to_string(i) + "].hierarchy";
        if (!use.hierarchy)
        {
            addError(result, "MODEL_SKELETON_REQUIRED", "Hierarchy use requires a definition.", location);
            continue;
        }
        const auto validation = validateGtsAnimationHierarchy(*use.hierarchy);
        validUses[i]          = validation.isValid();
        appendErrors(validation, location, result);
        const auto mappingLocation = "hierarchyUses[" + std::to_string(i) + "].modelNodeIndices";
        if (use.modelNodeIndices.empty())
        {
            if (std::ranges::any_of(use.hierarchy->nodes,
                                    [](const auto& node)
                                    {
                                        return !node.defaultMorphWeights.empty();
                                    }))
                addError(
                    result, "MODEL_MORPH_UNMAPPED", "Morph weights require a model node mapping.", mappingLocation);
            continue;
        }

        if (use.modelNodeIndices.size() != use.hierarchy->nodes.size())
            addError(result,
                     "MODEL_SKELETON_NODE_COUNT",
                     "Correspondence must cover every evaluation node.",
                     mappingLocation);
        std::set<uint32_t> seen;
        for (size_t j = 0; j < use.modelNodeIndices.size(); ++j)
        {
            const auto index = use.modelNodeIndices[j];
            const auto entry = mappingLocation + "[" + std::to_string(j) + "]";
            if (index >= asset.nodes.size())
                addError(result, "MODEL_SKELETON_NODE_RANGE", "Correspondence must reference a model node.", entry);
            if (!seen.insert(index).second)
                addError(result,
                         "MODEL_SKELETON_NODE_DUPLICATE",
                         "Evaluation nodes must map to distinct model nodes within a use.",
                         entry);
            if (j >= use.hierarchy->nodes.size() || index >= asset.nodes.size())
                continue;
            const auto& evaluationNode = use.hierarchy->nodes[j];
            const auto  count          = morphCount(asset.nodes[index]);
            if (evaluationNode.defaultMorphWeights.size() != count)
                addError(result, "MODEL_MORPH_WEIGHT_COUNT", "Morph weights must match the mapped mesh.", entry);
            if (count != 0)
            {
                if (mappedMorphs[index])
                    addError(result, "MODEL_MORPH_AMBIGUOUS", "A morph mesh node must have one pose owner.", entry);
                mappedMorphs[index] = true;
                const auto skin     = asset.nodes[index].skinBindingIndex;
                if (skin && *skin < asset.skinBindings.size() && asset.skinBindings[*skin].hierarchyUseIndex != i)
                    addError(result, "MODEL_MORPH_SKIN_MISMATCH", "Morphs and skin must use the same pose.", entry);
            }
            if (!evaluationNode.parentIndex)
                continue;
            const auto parent = *evaluationNode.parentIndex;
            if (parent >= use.modelNodeIndices.size() || use.modelNodeIndices[parent] >= asset.nodes.size())
                continue;
            const auto& children = asset.nodes[use.modelNodeIndices[parent]].children;
            if (std::find(children.begin(), children.end(), index) == children.end())
                addError(result,
                         "MODEL_SKELETON_NODE_HIERARCHY",
                         "Mapped evaluation parent must also be the model parent.",
                         entry);
        }
    }
    for (size_t i = 0; i < asset.skinBindings.size(); ++i)
    {
        const auto& association = asset.skinBindings[i];
        const auto  location    = "skinBindings[" + std::to_string(i) + "]";
        const auto  useIndex    = association.hierarchyUseIndex;
        if (useIndex == GtsModelSkinBinding::InvalidHierarchyUseIndex || useIndex >= asset.hierarchyUses.size())
            addError(result,
                     "MODEL_SKELETON_USE_OUT_OF_RANGE",
                     "Binding must select a model hierarchy use.",
                     location + ".hierarchyUseIndex");

        if (useIndex < validUses.size() && validUses[useIndex])
        {
            const auto validation =
                validateGtsSkinBinding(association.binding, *asset.hierarchyUses[useIndex].hierarchy);
            appendErrors(validation, location + ".hierarchyUses[" + std::to_string(useIndex) + "].binding", result);
        }
        else
            appendErrors(validateGtsSkinBinding(association.binding), location + ".binding", result);
    }
    for (size_t i = 0; i < asset.nodes.size(); ++i)
    {
        const auto& node = asset.nodes[i];
        if (!node.skinBindingIndex)
            continue;
        const auto location = "nodes[" + std::to_string(i) + "]";
        if (!node.meshIndex)
            addError(result,
                     "MODEL_SKIN_MESH_REQUIRED",
                     "A node selecting a skin binding must also select a mesh.",
                     location);
        if (*node.skinBindingIndex >= asset.skinBindings.size())
        {
            addError(result,
                     "MODEL_SKIN_BINDING_OUT_OF_RANGE",
                     "Node must select a model skin binding.",
                     location + ".skinBindingIndex");
            continue;
        }
        if (!node.meshIndex || *node.meshIndex >= asset.meshes.size())
            continue; // generic model validation reports invalid mesh references
        const auto& mesh        = asset.meshes[*node.meshIndex];
        const auto& association = asset.skinBindings[*node.skinBindingIndex];
        for (size_t primitive = 0; primitive < mesh.primitives.size(); ++primitive)
            validatePrimitiveSkin(mesh.primitives[primitive],
                                  association.binding,
                                  location + ".meshes[" + std::to_string(*node.meshIndex) + "].primitives[" +
                                      std::to_string(primitive) + "].skinBindings[" +
                                      std::to_string(*node.skinBindingIndex) + "]",
                                  result);
    }

    std::vector<size_t> parentCounts(asset.nodes.size(), 0);
    for (size_t nodeIndex = 0; nodeIndex < asset.nodes.size(); ++nodeIndex)
    {
        const GtsModelNode& node     = asset.nodes[nodeIndex];
        const std::string   location = "nodes[" + std::to_string(nodeIndex) + "]";
        if (node.meshIndex && *node.meshIndex >= asset.meshes.size())
        {
            addError(result, "MODEL_MESH_OUT_OF_RANGE", "Mesh index does not reference a model mesh.", location);
        }
        if (morphCount(node) && !mappedMorphs[nodeIndex])
            addError(result, "MODEL_MORPH_UNMAPPED", "A morph mesh node requires a mapped pose node.", location);
        if (!hasFiniteElements(node.localTransform))
        {
            addError(result, "MODEL_TRANSFORM_NONFINITE", "Local transform contains a nonfinite value.", location);
        }
        for (uint32_t child : node.children)
        {
            if (child >= asset.nodes.size())
            {
                addError(result, "MODEL_CHILD_OUT_OF_RANGE", "Child index does not reference a model node.", location);
                continue;
            }
            if (++parentCounts[child] > 1)
            {
                addError(result,
                         "MODEL_NODE_MULTIPLE_PARENTS",
                         "A node must have only one incoming child reference.",
                         location);
            }
        }
    }

    std::vector<bool>     roots(asset.nodes.size(), false);
    std::vector<uint32_t> pending;
    for (uint32_t root : asset.rootNodes)
    {
        if (root >= asset.nodes.size())
        {
            addError(result, "MODEL_ROOT_OUT_OF_RANGE", "Root index does not reference a model node.", "rootNodes");
            continue;
        }
        if (roots[root])
        {
            addError(result, "MODEL_ROOT_DUPLICATE", "Root indices must be unique.", "rootNodes");
        }
        if (parentCounts[root] != 0)
        {
            addError(result, "MODEL_ROOT_HAS_PARENT", "A root must not also be a child.", "rootNodes");
        }
        roots[root] = true;
        pending.push_back(root);
    }

    // iterative traversal also handles deeply nested or cyclic malformed input
    std::vector<bool> reached(asset.nodes.size(), false);
    while (!pending.empty())
    {
        const uint32_t nodeIndex = pending.back();
        pending.pop_back();
        if (reached[nodeIndex])
        {
            continue;
        }
        reached[nodeIndex] = true;
        for (uint32_t child : asset.nodes[nodeIndex].children)
        {
            if (child < asset.nodes.size())
            {
                pending.push_back(child);
            }
        }
    }
    for (size_t nodeIndex = 0; nodeIndex < asset.nodes.size(); ++nodeIndex)
    {
        if (!reached[nodeIndex])
        {
            addError(result,
                     "MODEL_NODE_UNREACHABLE",
                     "Node is unreachable from roots (missing root or hierarchy cycle).",
                     "nodes[" + std::to_string(nodeIndex) + "]");
        }
    }
    if (!result.isValid())
        return result;

    std::set<uint32_t> garments;
    for (const auto& cloth : asset.cloth)
    {
        const auto location = "cloth on node " + std::to_string(cloth.garmentNode);
        if (cloth.garmentNode >= asset.nodes.size() || !garments.insert(cloth.garmentNode).second)
        {
            addError(result, "MODEL_CLOTH_NODE", "Invalid or duplicate garment.", location);
            continue;
        }
        const auto& node = asset.nodes[cloth.garmentNode];
        if (!node.meshIndex || node.skinBindingIndex != cloth.skinBinding || cloth.particles.empty() ||
            cloth.triangles.empty())
        {
            addError(result, "MODEL_CLOTH_MESH", "Expected a skinned garment and simulation surface.", location);
            continue;
        }
        const auto joints = asset.skinBindings[cloth.skinBinding].binding.joints.size();
        for (const auto& particle : cloth.particles)
        {
            const auto& weights = particle.weights;
            if (!hasFiniteComponents(particle.position) || !hasFiniteComponents(weights) ||
                glm::any(glm::lessThan(weights, glm::vec4(0))) ||
                std::abs(glm::dot(weights, glm::vec4(1)) - 1) > GtsModelSkinWeightSumTolerance ||
                glm::any(glm::greaterThanEqual(particle.joints, glm::uvec4(joints))) ||
                !(particle.pin >= 0 && particle.pin <= 1))
            {
                addError(result, "MODEL_CLOTH_PARTICLE", "Invalid particle skin, position or pin.", location);
                break;
            }
        }

        // A consistently wound surface uses each directed edge at most once.
        std::set<std::pair<uint32_t, uint32_t>> edges;
        std::vector<std::vector<uint32_t>>      neighbours(cloth.particles.size());
        for (const auto& triangle : cloth.triangles)
        {
            if (glm::any(glm::greaterThanEqual(triangle, glm::uvec3(cloth.particles.size()))))
            {
                addError(result, "MODEL_CLOTH_INDEX", "Invalid particle index.", location);
                break;
            }
            const auto& a = cloth.particles[triangle.x].position;
            const auto  normal =
                glm::cross(cloth.particles[triangle.y].position - a, cloth.particles[triangle.z].position - a);
            if (!hasFiniteComponents(normal) || glm::dot(normal, normal) == 0)
            {
                addError(result, "MODEL_CLOTH_FACE", "Degenerate simulation triangle.", location);
                break;
            }
            for (int j = 0; j < 3; ++j)
            {
                const auto from = triangle[j];
                const auto to   = triangle[(j + 1) % 3];
                if (!edges.emplace(from, to).second)
                    addError(result, "MODEL_CLOTH_EDGE", "Duplicate directed edge on simulation surface.", location);
                neighbours[from].push_back(to);
            }
        }
        std::vector<bool>     connected(cloth.particles.size());
        std::vector<uint32_t> visit{0};
        while (!visit.empty())
        {
            const auto point = visit.back();
            visit.pop_back();
            if (connected[point])
                continue;
            connected[point] = true;
            for (const auto next : neighbours[point])
                visit.push_back(next);
        }
        if (std::ranges::find(connected, false) != connected.end())
            addError(result, "MODEL_CLOTH_DISCONNECTED", "Disconnected simulation surface.", location);

        size_t vertexCount = 0;
        for (const auto& primitive : asset.meshes[*node.meshIndex].primitives)
            vertexCount += primitive.positions().size();
        if (cloth.bindings.size() != vertexCount)
            addError(result, "MODEL_CLOTH_COUNT", "Expected one surface binding per garment vertex.", location);
        for (const auto& binding : cloth.bindings)
        {
            const auto& weights = binding.barycentric;
            if (binding.triangle >= cloth.triangles.size() || !hasFiniteComponents(binding.offset) ||
                !hasFiniteComponents(weights) || glm::any(glm::lessThan(weights, glm::vec3(0))) ||
                std::abs(glm::dot(weights, glm::vec3(1)) - 1) > 1e-5f ||
                !(binding.influence >= 0 && binding.influence <= 1))
            {
                addError(result, "MODEL_CLOTH_BINDING", "Invalid garment surface binding.", location);
                break;
            }
        }
    }
    return result;
}

GtsModelValidationResult validateGtsModelMaterial(const GtsModelMaterial& material)
{
    GtsModelValidationResult result;
    validateMaterial(material, "material", result);
    return result;
}

bool GtsModelValidationResult::isValid() const
{
    return diagnostics.empty();
}

GtsModelValidationResult validateGtsModelPrimitiveSkin(const GtsModelPrimitive& primitive,
                                                       const GtsSkinBinding&    binding)
{
    auto result = validateGtsModelPrimitive(primitive);
    validatePrimitiveSkin(primitive, binding, "primitive", result);
    return result;
}
