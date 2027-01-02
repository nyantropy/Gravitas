#pragma once
#include "ViewportEditing.h"
#include "SceneComposition.h"
#include "GridDisplay.h"
#include <cstddef>
#include <unordered_set>
class ECSWorld;
namespace gts::tools
{
    struct EngineToolInputCaptureComponent;
    struct ToolCommand;
    struct ToolShellView;
    struct WorkingPlanes;
    struct EngineToolPickRay;
    class GridEditor
    {
        public:
        void bind(const ViewportEditing& host, const scene::Composition& document, const WorkingPlanes& planes);
        void command(const ToolCommand& input);
        void describe(ToolShellView& view) const;
        bool painting() const;
        void cancel();
        void invalidate();
        std::optional<scene::Composition> preview(ECSWorld&                 world,
                                                  const WorkingPlanes&      planes,
                                                  const ViewportEditing&    host,
                                                  const scene::Composition& content,
                                                  const glm::mat4&          frame,
                                                  const std::string&        selection,
                                                  GridDisplay&              display);
        const scene::Composition*         proposal() const;
        const std::string&                message() const;
        std::vector<std::string>          branch;
        bool                              proposalChanged = false;

        private:
        bool sample(const EngineToolInputCaptureComponent& input, std::optional<glm::ivec2> hover);

        GridStroke                 stroke;
        std::unordered_set<size_t> visited;
        bool                       dragging  = false;
        bool                       shownDrag = false;
        std::optional<glm::ivec2>
        cell(ECSWorld& world, const WorkingPlanes& planes, const EngineToolPickRay& ray) const;
        std::optional<GridOverlay>        surface, proposedSurface;
        std::optional<GridStroke>         shown;
        std::optional<scene::Composition> proposed;
        glm::mat4                         placement{1};
        std::string                       focus;

        std::optional<GridDescription> grid;
        uint32_t                       brush     = 0;
        int                            parameter = 0;
        std::string                    profile;
    };
} // namespace gts::tools
