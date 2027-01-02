#include "GridDisplay.h"
#include "ECSWorld.h"
#include "TransformComponent.h"
#include "ToolEntityLabelComponent.h"
#include "DynamicMeshComponent.h"
#include "MaterialReferenceHelpers.h"
#include "BoundsComponent.h"
#include <utility>
namespace gts::tools
{
    void GridDisplay::clear(ECSWorld& world)
    {
        if (world.hasComponent<DynamicMeshComponent>(entity))
            world.destroyEntity(entity);
        entity = INVALID_ENTITY;
    }

    void GridDisplay::draw(ECSWorld& world, const GridOverlay& overlay, const glm::mat4& frame)
    {
        DynamicMeshComponent mesh;
        BoundsComponent      bounds;
        const auto           vertex = [&](glm::vec3 point, glm::vec4 color)
        {
            const auto p = glm::vec3(frame * glm::vec4(point, 1));
            if (mesh.vertices.empty())
                bounds.min = bounds.max = p;
            bounds.min = glm::min(bounds.min, p);
            bounds.max = glm::max(bounds.max, p);
            mesh.vertices.push_back({.pos = p, .color = color});
        };
        for (const auto& v : overlay.vertices)
            vertex(v.position + glm::vec3(0, .012f, 0), v.color);
        for (const auto& tri : overlay.triangles)
        {
            const auto i = tri.indices;
            if (overlay.vertices.at(i.x).color.a > 0)
                mesh.indices.insert(mesh.indices.end(), {i.x, i.y, i.z});
        }
        for (const auto& line : overlay.lines)
        {
            auto side = glm::cross(line.to - line.from, glm::vec3(0, 1, 0));
            if (glm::length(side) < .00001f)
                continue;
            side                  = glm::normalize(side) * (.5f * line.width);
            const auto      first = uint32_t(mesh.vertices.size());
            const glm::vec3 up{0, .023f, 0};
            for (auto p : {line.from - side, line.from + side, line.to + side, line.to - side})
                vertex(p + up, line.color);
            mesh.indices.insert(mesh.indices.end(), {first, first + 1, first + 2, first, first + 2, first + 3});
        }
        if (mesh.indices.empty())
        {
            clear(world);
            return;
        }
        if (!world.hasComponent<DynamicMeshComponent>(entity))
        {
            rendering::SurfaceMaterialDescriptor style;
            style.shaderFamily   = MaterialShaderFamily::Unlit;
            style.depthWrite     = false;
            style.doubleSided    = true;
            mesh.geometryVersion = 1;
            entity               = world.createEntityWith(TransformComponent{},
                                                          std::move(mesh),
                                                          bounds,
                                                          rendering::sharedSurfaceMaterialReference(world, style),
                                                          ToolEntityLabelComponent{"Grid", "Tools", false});
            return;
        }
        auto& current                               = world.getComponent<DynamicMeshComponent>(entity);
        current.vertices                            = std::move(mesh.vertices);
        current.indices                             = std::move(mesh.indices);
        world.getComponent<BoundsComponent>(entity) = bounds;
        rendering::markDynamicMeshChanged(world, entity);
    }
} // namespace gts::tools
