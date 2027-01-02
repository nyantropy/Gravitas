#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "GridEditor.h"
#include "ProceduralPreview.h"
#include "ViewportSlice.h"
#include "WorkingPlanes.h"
#include "AssetManifest.h"
#include "CompositionDocument.h"
#include "EngineToolCameraStateComponent.h"
#include "Entity.h"
#include "SceneComposition.h"
#include "SourceFile.h"
#include "TransformComponent.h"
#include "TriangleMesh.h"
#include "NodeInspector.h"
#include "UiDropdownWidget.h"
#include "WorldObjectTree.h"

class ECSWorld;
struct EcsControllerContext;

namespace gts::tools
{
    struct AssetDocument;
    struct EngineToolStateComponent;
    struct ToolCommand;
    struct ToolShellView;

    struct AssetDrag
    {
        const AssetDocument* asset = nullptr;
        std::string          markerType;
        std::string          effectId;
        bool                 pointLight = false;
    };

    struct WorldReload
    {
        std::string                               planeKey;
        float                                     planeHeight = 0;
        std::string                               sceneName;
        std::string                               selectedPlacement;
        std::filesystem::path                     destination;
        std::string                               file;
        std::optional<SourceRevision>             revision;
        std::shared_ptr<const scene::Composition> document;
        ObjectTreeBookmark                        tree;
        std::optional<ToolCameraPose>             camera;
        bool                                      anchored = false;
    };

    class WorldEditorSession
    {
        public:
        std::shared_ptr<const MarkerToolCatalog> markerCatalog;
        std::shared_ptr<CompositionDocument>     currentDocument() const;
        void                                     mount(const EcsControllerContext&          ctx,
                                                       EngineToolStateComponent&            state,
                                                       std::shared_ptr<CompositionDocument> next,
                                                       bool                                 anchored);
        WorldReload                              requestReload(const EcsControllerContext& ctx, Entity selection) const;
        void reopen(const EcsControllerContext& ctx, EngineToolStateComponent& state, const WorldReload& reload);
        void leaveWorld(ECSWorld& world);
        void finishStroke(ECSWorld& world);
        void syncScene(ECSWorld& world, EngineToolStateComponent& state);
        void execute(const EcsControllerContext& ctx, const ToolCommand& command, EngineToolStateComponent& state);
        void placeAsset(const EcsControllerContext& ctx,
                        EngineToolStateComponent&   state,
                        const AssetDocument&        asset,
                        std::optional<glm::vec3>    point = std::nullopt);
        void
        updateViewportEditing(const EcsControllerContext& ctx, EngineToolStateComponent& state, const AssetDrag& drag);
        void discardDocument(const EcsControllerContext& ctx, EngineToolStateComponent& state);
        void restoreLayout(const EcsControllerContext& ctx, EngineToolStateComponent& state);
        void updateView(const EcsControllerContext& ctx, EngineToolStateComponent& state, ToolShellView& view);

        private:
        void              updateGestures(const EcsControllerContext&, EngineToolStateComponent&, const AssetDrag&);
        void              updatePlacement(const EcsControllerContext& ctx, EngineToolStateComponent& state);
        void              updateBrush(ECSWorld& world, EngineToolStateComponent& state);
        void              saveSelection(const EcsControllerContext&, EngineToolStateComponent&, const ToolCommand&);
        void              editMarker(const EcsControllerContext&,
                                     EngineToolStateComponent&,
                                     const ToolCommand&,
                                     std::optional<glm::vec3> position = std::nullopt);
        const MarkerType* gridType(const scene::Node* node) const;
        void              describeMarkers(const EcsControllerContext&, ToolShellView&, const scene::Node*);
        void              snapMarker(const ECSWorld&, Entity, const scene::Marker&, TransformComponent&) const;
        void              resetViewportForDocument(const std::string& definitionId);
        void              replaceDocument(const EcsControllerContext&,
                                          EngineToolStateComponent&,
                                          const scene::Composition&,
                                          const NodePath&,
                                          const NodePath& branch = {});

        const scene::Node* updateHierarchy(const EcsControllerContext& ctx, Entity selection);
        scene::Node*       findNode(const ECSWorld& world, Entity entity, NodePath* path = nullptr);
        void               record(CompositionEdit edit);
        void               rescaleWater(ECSWorld& world, Entity entity, const scene::Node* node);
        void               place(const EcsControllerContext&        ctx,
                                 EngineToolStateComponent&          state,
                                 scene::Node                        node,
                                 const assets::AssetManifestBounds* bounds = nullptr,
                                 std::optional<glm::vec3>           point  = std::nullopt);
        void               clearAssetPreview(ECSWorld& world);
        void               apply(const EcsControllerContext& ctx,
                                 const CompositionEdit&      edit,
                                 bool                        forward,
                                 EngineToolStateComponent&   state);

        struct SlopeOverlay
        {
            struct Triangle
            {
                glm::vec3 a, b, c;
            };

            physics::TriangleMesh surface;
            glm::mat4             transform;
            std::vector<Triangle> steep;
        };

        struct MarkerPreview
        {
            std::string              issue;
            std::string              guideIssue;
            std::vector<MarkerGuide> guides;
        };

        std::optional<MarkerPreview>           markerPreview;
        std::optional<SlopeOverlay>            slopes;
        bool                                   showSlopes = false;
        std::vector<Entity>                    hidden;
        Entity                                 assetPreview = INVALID_ENTITY;
        Entity                                 placing      = INVALID_ENTITY;
        bool                                   alignSlope   = false;
        bool                                   drop         = false;
        scene::TerrainBrush                    brush;
        std::optional<CompositionEdit>         stroke;
        Entity                                 strokeEntity = INVALID_ENTITY;
        std::optional<glm::vec2>               lastStamp;
        GridEditor                             gridEditor;
        GridDisplay                            gridDisplay;
        ProceduralPreview                      procedural;
        std::string                            gridFocus;
        ViewportSlice                          slice;
        WorkingPlanes                          planes;
        NodeInspector                          inspector;
        std::string                            attachmentName;
        std::vector<gts::ui::UiDropdownOption> parentChoices;

        Entity                                      sceneAnchor = INVALID_ENTITY;
        Entity                                      root        = INVALID_ENTITY;
        std::shared_ptr<CompositionDocument>        draft       = std::make_shared<CompositionDocument>();
        std::shared_ptr<const assets::AssetCatalog> editCatalog;
        const assets::AssetCatalog&                 catalog();
        bool                                        renameAfterLoad = false;
        std::vector<Entity>                         liveTargets;

        WorldObjectTree tree;
        Entity          revealed       = INVALID_ENTITY;
        float           refreshSeconds = 0;
    };
} // namespace gts::tools
