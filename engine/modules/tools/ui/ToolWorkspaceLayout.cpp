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
            if (descriptor.id == ToolPaneId::WorkspaceTabs)
                descriptor.preferredSize = WorkspaceTabsWidth;
            if (descriptor.id == ToolPaneId::DocumentTabs)
                descriptor.leadingOffset = WorkspaceTabsWidth;
            if (workspace == ToolWorkspace::World && descriptor.id == ToolPaneId::StatusBar)
            {
                descriptor.dockArea      = ToolDockArea::MenuBar;
                descriptor.leadingOffset = WorkspaceTabsWidth;
                descriptor.preferredSize = 1.0f - WorkspaceTabsWidth;
            }
        }
        return descriptors;
    }

} // namespace gts::tools
