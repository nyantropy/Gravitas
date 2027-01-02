#pragma once
#include "GlmConfig.h"
#include <optional>
class ECSWorld;
namespace gts::tools
{
    struct ToolCommand;
    struct ToolShellView;
    struct WorkingPlanes;
    struct ViewportSlice
    {
        bool      lower = false, upper = false, follow = false, keepBelow = false;
        float     bottom = 0, top = 3;
        void      command(const ToolCommand& input);
        void      describe(ToolShellView& view) const;
        void      update(const WorkingPlanes& planes);
        void      publish(ECSWorld& world) const;
        glm::vec2 interval() const;
    };
} // namespace gts::tools
