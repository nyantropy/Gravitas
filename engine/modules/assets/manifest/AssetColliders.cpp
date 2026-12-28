#include "AssetColliders.h"
#include "AssetManifest.h"
#include "AssetSerializers.h"
#include "ECSWorld.h"
#include "RuntimeAssetPolicy.h"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>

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
    } // namespace

    std::vector<physics::ColliderShape>
    resolveAssetColliders(ECSWorld& world, const AssetManifest& manifest, std::vector<physics::ColliderShape> shapes)
    {
        for (auto& shape : shapes)
        {
            if (!std::holds_alternative<physics::TriangleMesh>(shape.geometry))
                continue;
            if (manifest.collisionNode.empty())
                throw std::invalid_argument("Asset '" + manifest.id + "' has no collisionNode");

            auto& cache = world.hasAny<CollisionMeshesComponent>() ? world.getSingleton<CollisionMeshesComponent>()
                                                                   : world.createSingleton<CollisionMeshesComponent>();
            auto  existing = cache.meshes.find(manifest.sourceModelPath);
            if (existing == cache.meshes.end())
            {
                const auto path = expectedCookedCollisionAssetPath(std::filesystem::path("resources/assets") /
                                                                   manifest.sourceModelPath);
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
                                   .try_emplace(manifest.sourceModelPath,
                                                mesh.debugName,
                                                physics::TriangleMesh(std::move(positions), mesh.indices))
                                   .first;
                }
                catch (const std::invalid_argument& failure)
                {
                    throw std::runtime_error("Invalid collision mesh " + path.string() + ": " + failure.what());
                }
            }
            if (existing->second.node != manifest.collisionNode)
                throw std::runtime_error("Rebuild the collision node for asset '" + manifest.id + "'");
            shape.geometry = existing->second.geometry;
        }
        return shapes;
    }
} // namespace gts::assets
