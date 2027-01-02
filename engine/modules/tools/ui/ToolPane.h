#pragma once
#include "TextureColorSpace.h"

#include <cstdint>
#include <optional>
#include <memory>
#include "MarkerToolCatalog.h"
#include "EngineToolWorkspaceComponent.h"
#include <string>
#include <vector>

#include "DebugDrawSettingsComponent.h"
#include "ToolCommand.h"
#include "EngineGizmoStateComponent.h"
#include "ToolPropertyTypes.h"
#include "ResourceTypes.h"
#include "UiDropdownWidget.h"
#include "UiWidget.h"
#include "WorldMarkers.h"

namespace gts::tools
{
    enum class ToolPaneId
    {
        WorkspaceTabs,
        DocumentTabs,
        ToolToolbar,
        ObjectBrowser,
        AssetBrowser,
        Dialogue,
        EffectHierarchy,
        Preview,
        PropertyInspector,
        StatusBar
    };

    enum class ToolDockArea
    {
        MenuBar,
        Toolbar,
        Left,
        Center,
        Right,
        Bottom,
        StatusBar
    };

    struct PaneDescriptor
    {
        ToolPaneId   id{};
        ToolDockArea dockArea                 = ToolDockArea::Center;
        const char*  title                    = "";
        bool         visibleInWorld           = true;
        bool         visibleInParticles       = true;
        bool         visibleInAssets          = true;
        int          order                    = 0;
        float        preferredSize            = 0.0f;
        float        preferredSizeInWorld     = 0.0f;
        float        preferredSizeInParticles = 0.0f;
        float        minimumSize              = 0.0f;
        float        leadingOffset            = 0.0f;
        float        preferredSizeInAssets    = 0.0f;
        bool         visibleInDialogue        = false;
    };

    bool paneVisibleInWorkspace(const PaneDescriptor& descriptor, ToolWorkspace workspace);

    enum class ObjectKind
    {
        None,
        Prefab,
        Actor,
        Group,
        Mesh,
        Terrain,
        WaterSurface,
        Watercourse,
        Waterfall,
        Light,
        Effect,
        Grid,
        GridElement,
        Generated
    };

    struct ToolSelectableRowData
    {
        std::string       id;
        std::string       primary;
        bool              selected = false;
        std::string       secondary{};
        bool              warning    = false;
        Entity            entity     = INVALID_ENTITY;
        size_t            depth      = 0;
        ObjectKind        kind       = ObjectKind::None;
        bool              expandable = false;
        bool              expanded   = false;
        std::string       prefab{};
        std::string       nodeName{};
        bool              documentRoot = false;
        std::string       thumbnail{};
        TextureColorSpace thumbnailSpace = TextureColorSpace::SRgb;
        std::string       folder{};
        std::string       usage{};
        std::string       dragKey{};
    };

    struct ProjectIndex;
    struct ToolShellView
    {
        std::shared_ptr<const ProjectIndex>      project;
        std::vector<gts::ui::UiDropdownOption>   pivots;
        bool                                     canExtract = false;
        bool                                     additive   = false;
        bool                                     range      = false;
        std::shared_ptr<const MarkerToolCatalog> markerCatalog;
        CreatePurpose                            createPurpose   = CreatePurpose::Standalone;
        bool                                     isolated        = false;
        bool                                     editingEffect   = false;
        ToolWorkspace                            activeWorkspace = ToolWorkspace::World;
        std::vector<ToolSelectableRowData>       documents;
        std::optional<ToolCommandType>           shortcut;
        std::optional<ToolCommand>               confirmLoad;
        std::optional<ToolCommand>               renameDocument;

        float topBarHeight          = 0.032f;
        float viewportToolbarHeight = 0.030f;
        float leftPaneWidth         = 0.220f;
        float rightPaneWidth        = 0.300f;
        float bottomDockHeight      = 0.140f;
        float bottomBarHeight       = 0.030f;
        float viewportX             = 0.220f;
        float viewportY             = 0.062f;
        float viewportWidth         = 0.480f;
        float viewportHeight        = 0.768f;

        std::string                            activeSceneName;
        bool                                   debugGuidesAvailable = false;
        debugdraw::WorldOverlays               overlays;
        std::vector<WorldMarker>               markers;
        debugdraw::ColliderFilter              colliderFilter{};
        std::string                            collisionNode;
        ColliderSource                         colliderSource = ColliderSource::Volume;
        std::string                            status;
        std::vector<ToolSelectableRowData>     scenes;
        std::array<DockRange, DockCount>       docks{};
        bool                                   maximized         = false;
        UiHandle                               contextMenuTarget = UI_INVALID_HANDLE;
        UiVec2                                 contextMenuPosition{};
        bool                                   projectOpen = false;
        bool                                   canAttach   = false;
        std::string                            attachmentName;
        std::string                            hierarchySearch;
        std::vector<ToolSelectableRowData>     objects;
        std::vector<gts::ui::UiDropdownOption> additions;
        std::size_t                            objectCount    = 0;
        size_t                                 page           = 0;
        size_t                                 pages          = 0;
        bool                                   canUndo        = false;
        bool                                   canRedo        = false;
        bool                                   canInspect     = false;
        bool                                   prefabSelected = false;
        std::string                            texturePreview;
        TextureColorSpace                      texturePreviewSpace = TextureColorSpace::SRgb;
        bool                                   textureSelected     = false;
        bool                                   surfaceSelected     = false;
        bool                                   canPlace            = false;
        bool                                   assetMissing        = false;
        bool                                   documentDirty       = false;
        bool                                   hasDocument         = false;
        std::string                            documentName;
        EngineGizmoMode                        gizmoMode = EngineGizmoMode::Move;
        bool                                   snap      = false;
        bool                                   gizmos    = false;

        std::vector<ToolSelectableRowData> assets;
        std::string                        assetTitle;
        std::string                        assetSearch;
        std::string                        previewMessage;

        bool            particleEditable = false;
        bool            particleLoaded   = false;
        bool            particleDirty    = false;
        bool            particlePlaying  = false;
        std::string     particleTitle    = "No Effect";
        std::string     particlePath;
        texture_id_type previewTexture           = 0;
        uint32_t        previewRenderedParticles = 0;
        uint32_t        previewMaxParticles      = 0;
        float           previewTimeScale         = 1.0f;
        bool            previewLooping           = false;

        std::vector<ToolSelectableRowData> emitters;
        std::vector<ToolPropertySection>   propertySections;
    };

    class ToolPane
    {
        public:
        virtual ~ToolPane() = default;

        virtual const PaneDescriptor& descriptor() const = 0;
        virtual UiHandle              root() const       = 0;
        virtual void
        build(gts::ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font, const UiLayoutSpec& layout) = 0;
        virtual void update(gts::ui::UiWidgetContext& context,
                            const ToolShellView&      view,
                            const UiLayoutSpec&       layout,
                            bool                      visible)                                                  = 0;
        virtual void onEvent(gts::ui::UiWidgetContext& context,
                             UiEvent&                  event,
                             ToolCommandQueue&         commands,
                             const ToolShellView&      view)                                                    = 0;
        virtual void destroy(gts::ui::UiWidgetContext& context)                                                 = 0;
    };
} // namespace gts::tools
