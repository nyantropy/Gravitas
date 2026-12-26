#pragma once

#include <cstddef>
#include <string>
#include <variant>
#include <vector>

#include "AssetManifest.h"
#include "DirectoryListing.h"
#include "Entity.h"
#include "SceneComposition.h"
#include "TransformComponent.h"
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
        void syncScene(ECSWorld& world, EngineToolStateComponent& state);
        void execute(const EcsControllerContext& ctx, const ToolCommand& command, EngineToolStateComponent& state);
        void place(const EcsControllerContext&        ctx,
                   EngineToolStateComponent&          state,
                   scene::Node                        node,
                   const assets::AssetManifestBounds* bounds = nullptr);
        void restoreLayout(const EcsControllerContext& ctx, EngineToolStateComponent& state);
        void fillView(const EcsControllerContext& ctx, const EngineToolStateComponent& state, ToolShellView& view);
        bool confirmDiscard(const std::string& action, std::string& status);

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
            NodePath                                                             path;
            Entity                                                               liveTarget = INVALID_ENTITY;
            std::variant<TransformEdit, SourceEdit, SubtreeEdit, RelocationEdit> change;
            std::size_t                                                          siblingIndex     = 0;
            std::size_t                                                          previousRevision = 0;
            std::size_t                                                          revision         = 0;
        };

        scene::Node* findNode(const ECSWorld& world, Entity entity, NodePath* path = nullptr);
        void         record(Edit edit);
        void apply(const EcsControllerContext& ctx, const Edit& edit, bool forward, EngineToolStateComponent& state);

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
        std::string                            pendingDiscard;
        std::size_t                            revision      = 0;
        std::size_t                            savedRevision = 0;
        std::size_t                            nextRevision  = 1;
        std::vector<Edit>                      history;
        std::size_t                            cursor = 0;

        bool                hierarchy = false;
        std::string         search;
        std::vector<Entity> objects;
        std::size_t         page           = 0;
        Entity              revealed       = INVALID_ENTITY;
        float               refreshSeconds = 0;
    };
} // namespace gts::tools
