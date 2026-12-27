#include "GtsRealizedGeometry.h"

#include "MeshAssetGeometry.h"
#include <stdexcept>

namespace
{
    void includePoint(gts::rendering::AssetBounds& bounds, const glm::vec3& point)
    {
        bounds.min   = bounds.valid ? glm::min(bounds.min, point) : point;
        bounds.max   = bounds.valid ? glm::max(bounds.max, point) : point;
        bounds.valid = true;
    }

    std::vector<gts::rendering::AssetBounds> morphBounds(std::span<const GtsMorphTarget> targets)
    {
        std::vector<gts::rendering::AssetBounds> bounds(targets.size());
        for (size_t i = 0; i < targets.size(); ++i)
            for (const auto& delta : targets[i].positionDeltas)
                includePoint(bounds[i], delta);
        return bounds;
    }

    template <class Mesh> std::vector<GtsRealizedPrimitive> canonicalRanges(const Mesh& mesh)
    {
        std::vector<GtsRealizedPrimitive> result;
        for (const auto& range : mesh.primitives)
        {
            GtsRealizedMaterial material;
            if (range.materialIndex)
                material = *range.materialIndex;
            result.push_back({range.firstIndex, range.indexCount, std::move(material)});
        }
        return result;
    }
} // namespace

GtsRealizedGeometry::GtsRealizedGeometry(std::shared_ptr<const GtsPreparedStaticMesh> mesh)
    : storage(mesh), ranges(canonicalRanges(*mesh)), meshBounds(gts::rendering::computeAssetBounds(mesh->vertices)),
      deltaBounds(morphBounds(mesh->morphTargets))
{
}

GtsRealizedGeometry::GtsRealizedGeometry(std::shared_ptr<const GtsPreparedSkinnedMesh> mesh)
    : storage(mesh), ranges(canonicalRanges(*mesh)), deltaBounds(morphBounds(mesh->morphTargets))
{
    // Cloth can replace any fraction of the animated morph on a skinned vertex.
    for (auto& bounds : deltaBounds)
        includePoint(bounds, glm::vec3(0));
    // Stored/bind-space bounds only; animated/conservative bounds are not evaluated here.
    // Store bounds for the vertices influenced by each joint. Each frame only transforms the boxes.
    for (const auto& vertex : mesh->vertices)
    {
        includePoint(meshBounds, vertex.pos);
        for (int i = 0; i < 4; ++i)
        {
            if (vertex.weights[i] <= 0)
                continue;
            const size_t slot = vertex.joints[i];
            if (slot >= jointBounds.size())
                jointBounds.resize(slot + 1);
            includePoint(jointBounds[slot], vertex.pos);
        }
    }
}

std::span<const GtsMorphTarget> GtsRealizedGeometry::morphTargets() const
{
    if (const auto* mesh = staticMesh())
        return mesh->morphTargets;
    if (const auto* mesh = skinnedMesh())
        return mesh->morphTargets;
    return {};
}

gts::rendering::AssetBounds GtsRealizedGeometry::worldBounds(const glm::mat4&                   placement,
                                                             std::span<const glm::mat4>         palette,
                                                             std::span<const float>             morphWeights,
                                                             const gts::rendering::AssetBounds* cloth) const
{
    if (morphWeights.size() != deltaBounds.size())
        throw std::runtime_error("Morph weights must cover the mesh targets");
    // Signed weights may reverse each interval. Expand in bind space before
    // transforming each joint box so skinning cannot move a visible morph outside it.
    glm::vec3 deltaMin(0), deltaMax(0);
    for (size_t i = 0; i < morphWeights.size(); ++i)
    {
        const auto a = morphWeights[i] * deltaBounds[i].min;
        const auto b = morphWeights[i] * deltaBounds[i].max;
        deltaMin += glm::min(a, b);
        deltaMax += glm::max(a, b);
    }
    gts::rendering::AssetBounds result;
    const auto                  includeBox = [&](const glm::vec3& min, const glm::vec3& max, const glm::mat4& transform)
    {
        const glm::vec3 center = transform * glm::vec4((min + max) * 0.5f, 1);
        const glm::mat3 linear(transform);
        const glm::mat3 absolute{glm::abs(linear[0]), glm::abs(linear[1]), glm::abs(linear[2])};
        const glm::vec3 extent = absolute * ((max - min) * 0.5f);
        includePoint(result, center - extent);
        includePoint(result, center + extent);
    };

    if (!skinnedMesh())
    {
        if (meshBounds.valid)
            includeBox(meshBounds.min + deltaMin, meshBounds.max + deltaMax, placement);
        return result;
    }

    if (palette.size() < jointBounds.size())
        throw std::runtime_error("Skin palette does not cover the mesh joint slots");

    // Displacement follows skinning, so only placement can scale or rotate it.
    if (cloth)
        includeBox(cloth->min, cloth->max, placement);

    // Normalized, nonnegative weights keep each blended vertex inside the union's enclosing box.
    for (size_t slot = 0; slot < jointBounds.size(); ++slot)
        if (jointBounds[slot].valid)
            includeBox(jointBounds[slot].min + deltaMin, jointBounds[slot].max + deltaMax, placement * palette[slot]);
    return result;
}

GtsRealizedGeometry::GtsRealizedGeometry(std::shared_ptr<const gts::rendering::MeshAssetData> mesh,
                                         const std::filesystem::path&                         referenceDirectory)
    : storage(mesh), meshBounds(mesh->bounds)
{
    for (const auto& range : mesh->submeshes)
    {
        GtsRealizedMaterial material;
        if (!range.material.empty())
            material = GtsExternalMaterialReference{range.material, referenceDirectory};
        ranges.push_back({range.firstIndex, range.indexCount, std::move(material)});
    }
    if (ranges.empty())
        ranges.push_back({0, static_cast<uint32_t>(mesh->indices.size()), {}});
}

GtsGeometryProfile GtsRealizedGeometry::profile() const
{
    return skinnedMesh() ? GtsGeometryProfile::Skinned : GtsGeometryProfile::Static;
}

const GtsPreparedSkinnedMesh* GtsRealizedGeometry::skinnedMesh() const
{
    const auto* mesh = std::get_if<std::shared_ptr<const GtsPreparedSkinnedMesh>>(&storage);
    return mesh ? mesh->get() : nullptr;
}

const GtsPreparedStaticMesh* GtsRealizedGeometry::staticMesh() const
{
    const auto* mesh = std::get_if<std::shared_ptr<const GtsPreparedStaticMesh>>(&storage);
    return mesh ? mesh->get() : nullptr;
}

std::span<const GtsStaticVertex> GtsRealizedGeometry::staticVertices() const
{
    if (const auto* mesh = staticMesh())
        return mesh->vertices;
    if (const auto* mesh = std::get_if<std::shared_ptr<const gts::rendering::MeshAssetData>>(&storage))
        return (*mesh)->vertices;
    return {};
}

std::span<const uint32_t> GtsRealizedGeometry::indices() const
{
    return std::visit(
        [](const auto& mesh) -> std::span<const uint32_t>
        {
            return mesh->indices;
        },
        storage);
}

MeshGeometryMetadata GtsRealizedGeometry::metadata() const
{
    if (const auto* mesh = staticMesh())
        return mesh->metadata;
    if (const auto* mesh = skinnedMesh())
        return mesh->metadata;
    return gts::rendering::meshMetadataFromAssetData(
        *std::get<std::shared_ptr<const gts::rendering::MeshAssetData>>(storage));
}

const gts::rendering::AssetBounds& GtsRealizedGeometry::bounds() const
{
    return meshBounds;
}

std::span<const GtsRealizedPrimitive> GtsRealizedGeometry::primitives() const
{
    return ranges;
}
