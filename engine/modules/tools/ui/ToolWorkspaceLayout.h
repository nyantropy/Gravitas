#pragma once
#include "ToolPane.h"
#include <vector>
namespace gts::tools
{
    // The remaining width is reserved for World's status text.
    inline constexpr float WorkspaceTabsWidth = 0.43f;

    std::vector<PaneDescriptor> applyToolWorkspacePaneRoles(const std::vector<PaneDescriptor>& descriptors,
                                                            ToolWorkspace                      workspace);
} // namespace gts::tools
