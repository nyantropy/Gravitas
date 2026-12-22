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
                descriptor.dockArea      = ToolDockArea::MenuBar;
                descriptor.leadingOffset = 0.57f;
                descriptor.preferredSize = 0.43f;
            }
        }
        return descriptors;
    }

} // namespace gts::tools
