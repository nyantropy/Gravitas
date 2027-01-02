#pragma once
#include "ViewportEditing.h"
#include <cstddef>
#include <unordered_set>
namespace gts::tools
{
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
        std::optional<glm::ivec2> cell(const WorkingPlanes& planes, const EngineToolPickRay& ray) const;

        private:
        std::optional<GridDescription> grid;
        uint32_t                       brush     = 0;
        int                            parameter = 0;
        std::string                    profile;
    };
} // namespace gts::tools
