#pragma once
#include "ViewportEditing.h"
#include "EngineToolRaycast.h"
class ECSWorld;
namespace gts::tools
{
    struct ToolCommand;
    struct ToolShellView;
    struct EngineToolOrbitCameraState;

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
        void                         describe(ECSWorld& world, ToolShellView& view) const;
        void                         execute(const ToolCommand& cmd);
        void frameView(ECSWorld& world, EngineToolOrbitCameraState& orbit, glm::vec3 centre, float radius) const;
    };
} // namespace gts::tools
