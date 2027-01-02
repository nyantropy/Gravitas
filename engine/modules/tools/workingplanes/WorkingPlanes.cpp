#include "WorkingPlanes.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_set>
namespace gts::tools
{
    std::optional<glm::vec2> WorkingPlanes::coordinates(const EngineToolPickRay& ray) const
    {
        const auto              inverse = glm::inverse(frame);
        const EngineToolPickRay local{glm::vec3(inverse * glm::vec4(ray.origin, 1)),
                                      glm::vec3(inverse * glm::vec4(ray.direction, 0))};
        const auto              position = intersectRayPlane(local, {}, {0, 1, 0});
        if (!position)
            return std::nullopt;
        return glm::vec2(position->x, position->z);
    }
    glm::vec3 WorkingPlanes::point(glm::vec2 uv) const
    {
        return glm::vec3(frame * glm::vec4(uv.x, 0, uv.y, 1));
    }
    std::optional<EngineToolHit> WorkingPlanes::hit(const EngineToolPickRay& ray) const
    {
        const auto uv = coordinates(ray);
        if (!uv)
            return std::nullopt;
        return EngineToolHit{INVALID_ENTITY,
                             INVALID_ENTITY,
                             glm::distance(point(*uv), ray.origin),
                             glm::normalize(glm::cross(glm::vec3(frame[2]), glm::vec3(frame[0])))};
    }
    const WorkingPlane* WorkingPlanes::active() const
    {
        const auto found = std::ranges::find(choices, selected, &WorkingPlane::key);
        return found == choices.end() ? nullptr : &*found;
    }
    void
    WorkingPlanes::refresh(const ViewportEditing& host, const scene::Composition& content, const glm::mat4& placement)
    {
        choices.clear();
        WorkingPlane manual;
        manual.key      = "@manual";
        manual.label    = "Manual height";
        manual.origin.y = manualHeight;
        choices.push_back(manual);
        if (host.planes)
        {
            std::unordered_set<std::string> keys{manual.key};
            for (auto& plane : host.planes(content))
            {
                if (plane.key.empty() || plane.label.empty() || !keys.insert(plane.key).second ||
                    !(std::abs(glm::length(plane.u) - 1) < .001f && std::abs(glm::length(plane.v) - 1) < .001f &&
                      std::abs(glm::dot(plane.u, plane.v)) < .001f && plane.halfExtent.x > 0 &&
                      plane.halfExtent.y > 0) ||
                    (plane.heightRange && !(plane.heightRange->x < plane.heightRange->y)))
                    throw std::invalid_argument("Invalid working plane " + plane.key);
                choices.push_back(std::move(plane));
            }
        }
        const auto* plane = active();
        if (!plane)
        {
            selected.clear();
            return;
        }
        frame = placement * glm::mat4(glm::vec4(plane->u, 0),
                                      glm::vec4(glm::cross(plane->v, plane->u), 0),
                                      glm::vec4(plane->v, 0),
                                      glm::vec4(plane->origin, 1));
        if (!(std::abs(glm::determinant(frame)) > 1.e-9f))
        {
            selected.clear();
            throw std::invalid_argument("Invalid working plane transform");
        }
    }
} // namespace gts::tools
