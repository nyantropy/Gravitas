#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "AssetManifest.h"
#include "DirectoryListing.h"
#include "EditHistory.h"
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
    struct AssetBrowserEntry;
    struct EngineToolStateComponent;
    struct ToolCommand;
    struct ToolShellView;

    struct WorldReload
    {
        std::string                               sceneName;
        std::string                               selectedPlacement;
        std::string                               file;
        std::optional<SourceRevision>             revision;
        std::shared_ptr<const scene::Composition> document;
        ObjectTreeBookmark                        tree;
        std::optional<ToolCameraPose>             camera;
        bool                                      sceneFile = false;
        bool                                      objects   = false;
        bool                                      anchored  = false;
    };

    class WorldEditorSession
    {
        public:
        WorldReload requestReload(const EcsControllerContext& ctx, Entity selection) const;
        void        reopen(const EcsControllerContext& ctx, EngineToolStateComponent& state, const WorldReload& reload);
        void updatePlacement(const EcsControllerContext& ctx, EngineToolStateComponent& state);
        void updateBrush(ECSWorld& world, EngineToolStateComponent& state);
        void leaveWorld(ECSWorld& world);
        void finishStroke(ECSWorld& world);
        void syncScene(ECSWorld& world, EngineToolStateComponent& state);
        void execute(const EcsControllerContext& ctx, const ToolCommand& command, EngineToolStateComponent& state);
        void placeAsset(const EcsControllerContext& ctx,
                        EngineToolStateComponent&   state,
                        const AssetBrowserEntry&    asset,
                        std::optional<glm::vec3>    point = std::nullopt);
        void updateAssetDrag(const EcsControllerContext& ctx,
                             EngineToolStateComponent&   state,
                             const AssetBrowserEntry*    asset,
                             bool                        released);
        void restoreLayout(const EcsControllerContext& ctx, EngineToolStateComponent& state);
        void updateView(const EcsControllerContext& ctx, EngineToolStateComponent& state, ToolShellView& view);

        private:
        struct TransformEdit
        {
            TransformComponent before;
            TransformComponent after;
        };
        struct SourceEdit
        {
            scene::NodeSource before;
            scene::NodeSource after;
        };
        struct ColliderEdit
        {
            scene::ColliderOverride before;
            scene::ColliderOverride after;
            uint32_t                previousSelection = 0;
            uint32_t                selection         = 0;
        };
        struct NameEdit
        {
            std::string before, after;
        };
        struct GroupEdit
        {
            std::string name;
        };
        struct SubtreeEdit
        {
            scene::Node node;
            bool        adding;
        };

        // Ordered undo restores sibling indices even when a replacement gets a new entity.
        // Named paths also survive moves that change indices in an ancestor.
        using NodePath = std::vector<std::string>;
        struct RelocationEdit
        {
            NodePath      destination;
            TransformEdit transform;
        };
        struct Edit
        {
            NodePath path;
            Entity   liveTarget = INVALID_ENTITY;
            std::variant<TransformEdit, SourceEdit, ColliderEdit, SubtreeEdit, GroupEdit, NameEdit, RelocationEdit>
                                                                                               change;
            std::size_t                                                                        siblingIndex = 0;
        };

        const scene::Node* updateHierarchy(const EcsControllerContext& ctx, Entity selection);
        scene::Node* findNode(const ECSWorld& world, Entity entity, NodePath* path = nullptr);
        void         record(Edit edit);
        void               place(const EcsControllerContext&        ctx,
                                 EngineToolStateComponent&          state,
                                 scene::Node                        node,
                                 const assets::AssetManifestBounds* bounds = nullptr,
                                 std::optional<glm::vec3>           point  = std::nullopt);
        void               clearAssetPreview(ECSWorld& world);
        void apply(const EcsControllerContext& ctx, const Edit& edit, bool forward, EngineToolStateComponent& state);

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

        std::optional<SlopeOverlay>            slopes;
        bool                                   showSlopes = false;
        std::vector<Entity>                    hidden;
        Entity                                 assetPreview = INVALID_ENTITY;
        Entity                                 placing    = INVALID_ENTITY;
        bool                                   alignSlope = false;
        bool                                   drop       = false;
        scene::TerrainBrush                    brush;
        std::optional<Edit>                    stroke;
        Entity                                 strokeEntity = INVALID_ENTITY;
        std::optional<glm::vec2>               lastStamp;
        NodeInspector                          inspector;
        bool                                   details = false;
        std::string                            attachmentName;
        std::vector<gts::ui::UiDropdownOption> parentChoices;

        Entity                                 sceneAnchor = INVALID_ENTITY;
        Entity                                 root        = INVALID_ENTITY;
        scene::Composition                     document;
        std::shared_ptr<const assets::AssetCatalog> editCatalog;
        const assets::AssetCatalog& catalog();
        bool                                   renameAfterLoad  = false;
        bool                                   editingScene = false;
        bool                                   creatingDocument = false;
        DirectoryListing                       definitions{".json"};
        std::vector<gts::ui::UiDropdownOption> prefabChoices;
        std::string                            fileName;
        std::string                            openedName;
        std::optional<SourceRevision>          openedRevision;
        EditHistory<Edit>                      history;

        WorldObjectTree     tree;
        bool                hierarchy      = false;
        Entity              revealed       = INVALID_ENTITY;
        float               refreshSeconds = 0;
    };
} // namespace gts::tools
