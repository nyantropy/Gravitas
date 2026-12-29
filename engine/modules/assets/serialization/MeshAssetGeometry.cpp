#include "MeshAssetGeometry.h"
#include "AssetSerializers.h"
#include <filesystem>
#include <stdexcept>

namespace gts::rendering
{
    std::string resolveSubmeshMaterialPath(const std::string& meshPath, const AssetReference& material)
    {
        if (material.logicalPath.empty())
            return {};

        std::filesystem::path materialPath(material.logicalPath);
        if (materialPath.is_absolute())
            return materialPath.string();

        const std::filesystem::path meshParent = std::filesystem::path(meshPath).parent_path();
        if (meshParent.empty())
            return materialPath.string();

        return (meshParent / materialPath).lexically_normal().string();
    }

    assets::AppearancePart meshAppearancePart(const SubmeshAssetData& range, const MaterialAssetData& material)
    {
        return {"",
                material.debugName,
                hasVertexAttribute(range.attributes, VertexAttributeFlags::Color),
                !material.baseColorTexture.empty(),
                hasVertexAttribute(range.attributes, VertexAttributeFlags::UV0),
                0,
                material.id};
    }

    std::vector<gts::assets::AppearancePart> loadMeshAppearanceParts(const std::string& path)
    {
        MeshAssetData mesh;
        std::string error;
        if (!MeshAssetSerializer::readFile(path, mesh, &error))
            throw std::runtime_error(path + ": " + error);
        std::vector<gts::assets::AppearancePart> parts;
        for (const auto& range : mesh.submeshes)
        {
            MaterialAssetData material;
            const auto source = resolveSubmeshMaterialPath(path, range.material);
            if (!MaterialAssetSerializer::readFile(source, material, &error))
                throw std::runtime_error(source + ": " + error);
            parts.push_back(meshAppearancePart(range, material));
        }
        return parts;
    }

    AssetBounds computeAssetBounds(const std::vector<GtsStaticVertex>& vertices)
    {
        AssetBounds bounds;
        if (vertices.empty())
            return bounds;

        bounds.min   = vertices.front().pos;
        bounds.max   = vertices.front().pos;
        bounds.valid = true;

        for (const GtsStaticVertex& vertex : vertices)
        {
            bounds.min = glm::min(bounds.min, vertex.pos);
            bounds.max = glm::max(bounds.max, vertex.pos);
        }

        return bounds;
    }

    MeshGeometryMetadata meshMetadataFromAssetData(const MeshAssetData& asset)
    {
        return MeshGeometryMetadata{asset.attributes,
                                    static_cast<uint32_t>(asset.vertices.size()),
                                    static_cast<uint32_t>(asset.indices.size()),
                                    asset.generatedNormals,
                                    asset.generatedTangents};
    }
} // namespace gts::rendering
