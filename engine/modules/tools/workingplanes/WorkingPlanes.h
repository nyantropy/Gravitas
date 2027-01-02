#pragma once
#include "ViewportEditing.h"
#include "EngineToolRaycast.h"
namespace gts::tools
{
    struct WorkingPlanes
    {
        std::vector<WorkingPlane> choices;
        std::string               selected;
        float                     manualHeight = 0;
        glm::mat4                 frame{1};
        void refresh(const ViewportEditing& host, const scene::Composition& content, const glm::mat4& placement);
        const WorkingPlane*          active() const;
        std::optional<glm::vec2>     coordinates(const EngineToolPickRay& ray) const;
        glm::vec3                    point(glm::vec2 uv) const;
        std::optional<EngineToolHit> hit(const EngineToolPickRay& ray) const;
    };
} // namespace gts::tools
