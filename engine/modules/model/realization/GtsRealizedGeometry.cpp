#include "GtsRealizedGeometry.h"

#include "MeshAssetGeometry.h"
#include <algorithm>
#include <cmath>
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
        if (morphWeights[i] == 0.0f)
            continue;
        const auto a = morphWeights[i] * deltaBounds[i].min;
        const auto b = morphWeights[i] * deltaBounds[i].max;
        deltaMin += glm::min(a, b);
        deltaMax += glm::max(a, b);
    }
    gts::rendering::AssetBounds result;
    const auto&                 basisX     = placement[0];
    const auto&                 basisY     = placement[1];
    const auto&                 basisZ     = placement[2];
    const auto&                 origin     = placement[3];
    const auto                  includeBox = [&](const glm::vec3& min, const glm::vec3& max, const glm::mat4* joint)
    {
        // Bounds only need the spatial rows of placement * joint.
        const auto column = [&](int i)
        {
            if (!joint)
                return glm::vec3(placement[i]);
            const auto& v = (*joint)[i];
            return glm::vec3(basisX.x * v.x + basisY.x * v.y + basisZ.x * v.z + origin.x * v.w,
                             basisX.y * v.x + basisY.y * v.y + basisZ.y * v.z + origin.y * v.w,
                             basisX.z * v.x + basisY.z * v.y + basisZ.z * v.z + origin.z * v.w);
        };
        const auto a           = column(0);
        const auto b           = column(1);
        const auto c           = column(2);
        const auto translation = column(3);
        const auto center      = (min + max) * 0.5f;
        const auto half        = (max - min) * 0.5f;
        // Project the box onto each world axis without constructing an absolute rotation/scale matrix.
        const auto project = [&](float x, float y, float z, float offset, float& low, float& high)
        {
            const float middle = (x * center.x + y * center.y) + (z * center.z + offset);
            const float radius = std::abs(x) * half.x + std::abs(y) * half.y + std::abs(z) * half.z;
            low                = result.valid ? std::min(low, middle - radius) : middle - radius;
            high               = result.valid ? std::max(high, middle + radius) : middle + radius;
        };
        project(a.x, b.x, c.x, translation.x, result.min.x, result.max.x);
        project(a.y, b.y, c.y, translation.y, result.min.y, result.max.y);
        project(a.z, b.z, c.z, translation.z, result.min.z, result.max.z);
        result.valid = true;
    };

    if (!skinnedMesh())
    {
        if (meshBounds.valid)
            includeBox(meshBounds.min + deltaMin, meshBounds.max + deltaMax, nullptr);
        return result;
    }

    if (palette.size() < jointBounds.size())
        throw std::runtime_error("Skin palette does not cover the mesh joint slots");

    // Displacement follows skinning, so only placement can scale or rotate it.
    if (cloth)
        includeBox(cloth->min, cloth->max, nullptr);

    // Normalized, nonnegative weights keep each blended vertex inside the union's enclosing box.
    for (size_t slot = 0; slot < jointBounds.size(); ++slot)
        if (jointBounds[slot].valid)
            includeBox(jointBounds[slot].min + deltaMin, jointBounds[slot].max + deltaMax, &palette[slot]);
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
