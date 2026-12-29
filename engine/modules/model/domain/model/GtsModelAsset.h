#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Appearance.h"
#include "GlmConfig.h"
#include "GtsModelImage.h"
#include "GtsModelCloth.h"
#include "GtsModelMaterial.h"
#include "GtsModelSkin.h"
#include "GtsVertexAttribute.h"

// 3 types of topology, but we are most likely only gonna use triangles
enum class GtsModelPrimitiveTopology
{
    Points,
    Lines,
    Triangles
};

struct GtsMorphTarget
{
    // Omitted streams contribute zero. Each present stream follows the base vertex order.
    std::vector<glm::vec3> positionDeltas;
    std::vector<glm::vec3> normalDeltas;
};

struct GtsModelPrimitive
{
    // what topo does this primitive have? spoiler its gonna be triangles everytime
    GtsModelPrimitiveTopology topology = GtsModelPrimitiveTopology::Triangles;

    // a primitive can have many attributes, like normals, and positions for example
    // so basically describes what each vertex contains
    std::vector<GtsVertexAttribute> attributes;

    // empty indices mean sequential vertices, but if we add indices, 3 of them each will describe one triangle
    std::vector<uint32_t> indices;

    // index for the material this primitive uses
    std::optional<uint32_t> materialIndex;
    std::vector<GtsMorphTarget> morphTargets;
    std::optional<GtsClothAttributes> cloth;

    std::span<const glm::vec3> positions() const;
};

struct GtsModelMesh
{
    std::string                    name;
    std::vector<GtsModelPrimitive> primitives;
};

struct GtsModelNode
{
    std::string name;
    glm::mat4   localTransform = glm::mat4(1.0f);

    // children are authoritative, meaning that a parent can be derived without duplicated state
    std::vector<uint32_t>   children;
    std::optional<uint32_t> meshIndex;
    std::optional<uint32_t> skinBindingIndex;
};

struct GtsAnimationHierarchy;

// each entry is a distinct occurrence, even when definitions are shared
// persistent asset identity and mutable pose state are not part of this value
struct GtsModelHierarchyUse
{
    std::shared_ptr<const GtsAnimationHierarchy> hierarchy;
    // Optional correspondence: evaluation node i denotes model node at [i].
    // Empty means unspecified; populated mappings cover the entire hierarchy.
    std::vector<uint32_t> modelNodeIndices;
};

// core struct, everything is accessed with indices
struct GtsModelAsset
{
    std::vector<GtsModelNode>        nodes;
    std::vector<uint32_t>            rootNodes;
    std::vector<GtsModelMesh>        meshes;
    std::vector<GtsModelMaterial>    materials;
    std::vector<GtsModelImage>       images;
    std::vector<GtsModelHierarchyUse> hierarchyUses;
    std::vector<GtsModelSkinBinding> skinBindings;
    std::vector<GtsModelCloth>        cloth;

    std::vector<gts::assets::AppearancePart> appearanceParts(bool flat) const;
};
