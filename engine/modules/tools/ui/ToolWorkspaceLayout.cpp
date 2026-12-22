#include "ToolWorkspaceLayout.h"
#include <vector>
#include "ToolPane.h"

namespace gts::tools
{
    std::vector<PaneDescriptor> applyToolWorkspacePaneRoles(const std::vector<PaneDescriptor>& baseDescriptors,
                                                            ToolWorkspace                      workspace)
    {
        std::vector<PaneDescriptor> descriptors = baseDescriptors;
        for (PaneDescriptor& descriptor : descriptors)
        {
            if (workspace == ToolWorkspace::World && descriptor.id == ToolPaneId::StatusBar)
            {
                descriptor.dockArea      = ToolDockArea::Toolbar;
                descriptor.leadingOffset = 0.40f;
                descriptor.preferredSize = 0.40f;
            }
        }
        return descriptors;
    }

} // namespace gts::tools
