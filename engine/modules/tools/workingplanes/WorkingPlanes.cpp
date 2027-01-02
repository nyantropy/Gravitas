#include "WorkingPlanes.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_set>
namespace gts::tools
{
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
