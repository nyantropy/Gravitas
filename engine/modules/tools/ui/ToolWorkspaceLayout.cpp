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

            switch (workspace)
            {
            case ToolWorkspace::World:
            {

                switch (descriptor.id)
                {
                case ToolPaneId::WorldViewport:
                    descriptor.dockArea             = ToolDockArea::Center;
                    descriptor.order                = 0;
                    descriptor.visibleInWorld       = true;
                    descriptor.preferredSizeInWorld = 0.0f;
                    descriptor.minimumSize          = 0.0f;
                    break;

                case ToolPaneId::SceneBrowser:
                    descriptor.dockArea             = ToolDockArea::Left;
                    descriptor.order                = 0;
                    descriptor.visibleInWorld       = true;
                    descriptor.preferredSizeInWorld = 0.0f;
                    break;

                case ToolPaneId::PropertyInspector:
                    descriptor.dockArea             = ToolDockArea::Right;
                    descriptor.order                = 0;
                    descriptor.visibleInWorld       = true;
                    descriptor.preferredSizeInWorld = 0.700f;
                    break;

                case ToolPaneId::Diagnostics:
                    descriptor.dockArea             = ToolDockArea::Right;
                    descriptor.order                = 1;
                    descriptor.visibleInWorld       = true;
                    descriptor.preferredSizeInWorld = 0.0f;
                    break;

                default:
                    break;
                }
            }
            break;
            case ToolWorkspace::Particles:
            {

                switch (descriptor.id)
                {
                case ToolPaneId::ParticlePreviewViewport:
                    descriptor.dockArea                 = ToolDockArea::Center;
                    descriptor.order                    = 0;
                    descriptor.visibleInParticles       = true;
                    descriptor.preferredSize            = 0.0f;
                    descriptor.preferredSizeInParticles = 0.0f;
                    descriptor.minimumSize              = 0.0f;
                    break;

                case ToolPaneId::WorldViewport:
                    descriptor.visibleInParticles = false;
                    break;

                case ToolPaneId::PropertyInspector:
                    descriptor.dockArea                 = ToolDockArea::Right;
                    descriptor.order                    = 0;
                    descriptor.visibleInParticles       = true;
                    descriptor.preferredSizeInParticles = 0.700f;
                    break;

                case ToolPaneId::Diagnostics:
                    descriptor.dockArea                 = ToolDockArea::Right;
                    descriptor.order                    = 1;
                    descriptor.visibleInParticles       = true;
                    descriptor.preferredSizeInParticles = 0.0f;
                    break;

                case ToolPaneId::EffectHierarchy:
                    descriptor.dockArea                 = ToolDockArea::Left;
                    descriptor.order                    = 0;
                    descriptor.visibleInParticles       = true;
                    descriptor.preferredSizeInParticles = 0.780f;
                    break;

                case ToolPaneId::EmitterDetails:
                    descriptor.dockArea                 = ToolDockArea::Left;
                    descriptor.order                    = 1;
                    descriptor.visibleInParticles       = true;
                    descriptor.preferredSizeInParticles = 0.220f;
                    break;

                default:
                    break;
                }
            }
            break;
            case ToolWorkspace::Assets:
            {

                switch (descriptor.id)
                {
                case ToolPaneId::MenuBar:
                case ToolPaneId::WorkspaceTabs:
                case ToolPaneId::ToolToolbar:
                case ToolPaneId::StatusBar:
                    descriptor.visibleInAssets = true;
                    break;

                case ToolPaneId::AssetBrowser:
                    descriptor.dockArea              = ToolDockArea::Left;
                    descriptor.order                 = 0;
                    descriptor.visibleInAssets       = true;
                    descriptor.preferredSizeInAssets = 0.0f;
                    break;

                case ToolPaneId::AssetPreview:
                    descriptor.dockArea              = ToolDockArea::Center;
                    descriptor.order                 = 0;
                    descriptor.visibleInAssets       = true;
                    descriptor.preferredSizeInAssets = 0.0f;
                    descriptor.minimumSize           = 0.0f;
                    break;

                case ToolPaneId::WorldViewport:
                    descriptor.visibleInAssets = false;
                    break;

                case ToolPaneId::PropertyInspector:
                    descriptor.dockArea              = ToolDockArea::Right;
                    descriptor.order                 = 0;
                    descriptor.visibleInAssets       = true;
                    descriptor.preferredSizeInAssets = 0.700f;
                    break;

                case ToolPaneId::Diagnostics:
                    descriptor.dockArea              = ToolDockArea::Right;
                    descriptor.order                 = 1;
                    descriptor.visibleInAssets       = true;
                    descriptor.preferredSizeInAssets = 0.0f;
                    break;

                default:
                    descriptor.visibleInAssets = false;
                    break;
                }
            }
            break;
            }
        }
        return descriptors;
    }

} // namespace gts::tools
