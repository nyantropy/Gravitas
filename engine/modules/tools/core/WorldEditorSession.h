#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "AssetManifest.h"
#include "DirectoryListing.h"
#include "EditHistory.h"
#include "Entity.h"
#include "SceneComposition.h"
#include "SourceFile.h"
#include "TransformComponent.h"
#include "TriangleMesh.h"
#include "NodeInspector.h"
#include "UiDropdownWidget.h"

class ECSWorld;
struct EcsControllerContext;

namespace gts::tools
{
    struct EngineToolStateComponent;
    struct ToolCommand;
    struct ToolShellView;

    class WorldEditorSession
    {
        public:
        void updatePlacement(const EcsControllerContext& ctx, EngineToolStateComponent& state);
        void updateBrush(ECSWorld& world, EngineToolStateComponent& state);
        void leaveWorld(ECSWorld& world);
        void finishStroke(ECSWorld& world);
        void syncScene(ECSWorld& world, EngineToolStateComponent& state);
        void execute(const EcsControllerContext& ctx, const ToolCommand& command, EngineToolStateComponent& state);
        void place(const EcsControllerContext&        ctx,
                   EngineToolStateComponent&          state,
                   scene::Node                        node,
                   const assets::AssetManifestBounds* bounds = nullptr);
        void restoreLayout(const EcsControllerContext& ctx, EngineToolStateComponent& state);
        const scene::Node* updateHierarchy(const EcsControllerContext& ctx, Entity selection);
        void               fillView(const ECSWorld& world, const scene::Node* selected, ToolShellView& view) const;
        bool               confirmDiscard(const std::string& action, std::string& status);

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
            std::variant<TransformEdit, SourceEdit, ColliderEdit, SubtreeEdit, RelocationEdit> change;
            std::size_t                                                                        siblingIndex = 0;
        };

        scene::Node* findNode(const ECSWorld& world, Entity entity, NodePath* path = nullptr);
        void         record(Edit edit);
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
        bool                                   editingScene = false;
        DirectoryListing                       definitions{".json"};
        std::vector<gts::ui::UiDropdownOption> prefabChoices;
        std::string                            fileName;
        std::string                            openedName;
        std::optional<SourceRevision>          openedRevision;
        std::string                            pendingDiscard;
        EditHistory<Edit>                      history;

        std::size_t pageCount() const;

        bool                hierarchy = false;
        std::string         search;
        std::vector<Entity> objects;
        std::size_t         page           = 0;
        Entity              revealed       = INVALID_ENTITY;
        float               refreshSeconds = 0;
    };
} // namespace gts::tools
