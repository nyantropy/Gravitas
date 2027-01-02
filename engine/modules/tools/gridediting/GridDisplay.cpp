#include "GridDisplay.h"
#include "ECSWorld.h"
#include "TransformComponent.h"
#include "ToolEntityLabelComponent.h"
#include "ToolInternalComponent.h"
#include "DynamicMeshComponent.h"
#include "MaterialReferenceHelpers.h"
#include "BoundsComponent.h"
#include <utility>
namespace gts::tools
{
    void GridDisplay::clear(ECSWorld& world)
    {
        for (const auto& [alpha, entity] : batches)
            if (world.hasComponent<DynamicMeshComponent>(entity))
                world.destroyEntity(entity);
        batches.clear();
    }
    void GridDisplay::draw(ECSWorld& world, const GridOverlay& overlay, const glm::mat4& frame)
    {
        // The scene vertex shader takes opacity from the material. Batch by style opacity.
        std::map<float, DynamicMeshComponent> meshes;
        BoundsComponent                       bounds;
        bool                                  firstPoint = true;
        const auto                            vertex = [&](DynamicMeshComponent& mesh, glm::vec3 point, glm::vec4 color)
        {
            const auto p = glm::vec3(frame * glm::vec4(point, 1));
            if (firstPoint)
                bounds.min = bounds.max = p;
            firstPoint = false;
            bounds.min = glm::min(bounds.min, p);
            bounds.max = glm::max(bounds.max, p);
            mesh.indices.push_back(uint32_t(mesh.vertices.size()));
            mesh.vertices.push_back({.pos = p, .color = color});
        };
        for (const auto& tri : overlay.triangles)
        {
            const auto i     = tri.indices;
            const auto alpha = overlay.vertices.at(i.x).color.a;
            if (alpha <= 0)
                continue;
            auto& mesh = meshes[alpha];
            for (auto index : {i.x, i.y, i.z})
            {
                const auto& v = overlay.vertices.at(index);
                vertex(mesh, v.position + glm::vec3(0, .012f, 0), v.color);
            }
        }
        for (const auto& line : overlay.lines)
        {
            auto side = glm::cross(line.to - line.from, glm::vec3(0, 1, 0));
            if (glm::length(side) < .00001f)
                continue;
            side = glm::normalize(side) * (.5f * line.width);
            const glm::vec3 up{0, .023f, 0};
            auto&           mesh = meshes[line.color.a];
            for (auto p :
                 {line.from - side, line.from + side, line.to + side, line.from - side, line.to + side, line.to - side})
                vertex(mesh, p + up, line.color);
        }
        std::erase_if(batches,
                      [&](const auto& pair)
                      {
                          if (meshes.contains(pair.first))
                              return false;
                          world.destroyEntity(pair.second);
                          return true;
                      });
        for (auto& [alpha, mesh] : meshes)
        {
            auto& entity = batches.try_emplace(alpha, INVALID_ENTITY).first->second;
            if (!world.hasComponent<DynamicMeshComponent>(entity))
            {
                rendering::SurfaceMaterialDescriptor style;
                style.shaderFamily   = MaterialShaderFamily::Unlit;
                style.baseColor.a    = alpha;
                style.depthWrite     = false;
                style.doubleSided    = true;
                mesh.geometryVersion = 1;
                entity               = world.createEntityWith(TransformComponent{},
                                                              std::move(mesh),
                                                              bounds,
                                                              rendering::sharedSurfaceMaterialReference(world, style),
                                                              ToolInternalComponent{},
                                                              ToolEntityLabelComponent{"Grid", "Tools", false});
                continue;
            }
            auto& current                               = world.getComponent<DynamicMeshComponent>(entity);
            current.vertices                            = std::move(mesh.vertices);
            current.indices                             = std::move(mesh.indices);
            world.getComponent<BoundsComponent>(entity) = bounds;
            rendering::markDynamicMeshChanged(world, entity);
        }
    }
} // namespace gts::tools
