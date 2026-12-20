#pragma once
#include "ToolPane.h"
#include <vector>
namespace gts::tools
{
    std::vector<PaneDescriptor> applyToolWorkspacePaneRoles(const std::vector<PaneDescriptor>& descriptors,
                                                            ToolWorkspace                      workspace);
}
