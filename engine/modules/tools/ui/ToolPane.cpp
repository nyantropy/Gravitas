#include "ToolPane.h"
#include <string>
#include <vector>
#include "ToolCommand.h"
#include "ToolPropertyTypes.h"
#include "ResourceTypes.h"
#include "UiWidget.h"

namespace gts::tools
{
    bool paneVisibleInWorkspace(const PaneDescriptor& descriptor, ToolWorkspace workspace)
    {
        switch (workspace)
        {
        case ToolWorkspace::World:
            return descriptor.visibleInWorld;
        case ToolWorkspace::Particles:
            return descriptor.visibleInParticles;
        case ToolWorkspace::Assets:
            return descriptor.visibleInAssets;
        case ToolWorkspace::Dialogue:
            return descriptor.visibleInDialogue;
        }
        return false;
    }
} // namespace gts::tools
