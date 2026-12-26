#pragma once

#include <cstddef>
#include <string>
#include <variant>
#include <vector>

#include "Entity.h"
#include "SceneComposition.h"
#include "TransformComponent.h"
#include "PrefabInspector.h"

class ECSWorld;
struct EcsControllerContext;

namespace gts::tools
{
    struct AssetBrowserEntry;
    struct EngineToolStateComponent;
    struct ToolCommand;
    struct ToolShellView;

    class WorldEditorSession
    {
        public:
        void syncScene(ECSWorld& world, EngineToolStateComponent& state);
        void execute(const EcsControllerContext& ctx, const ToolCommand& command, EngineToolStateComponent& state);
        void place(const EcsControllerContext& ctx, const AssetBrowserEntry& asset, EngineToolStateComponent& state);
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
        using NodePath = std::vector<std::size_t>;
        struct Edit
        {
            NodePath                                             path;
            Entity                                               liveTarget = INVALID_ENTITY;
            std::variant<TransformEdit, SourceEdit, SubtreeEdit> change;
            std::size_t                                          previousRevision = 0;
            std::size_t                                          revision         = 0;
        };

        scene::Node* findNode(const ECSWorld& world, Entity entity, NodePath* path = nullptr);
        void         record(Edit edit);
        void apply(const EcsControllerContext& ctx, const Edit& edit, bool forward, EngineToolStateComponent& state);

        PrefabInspector inspector;
        bool            details = false;
        std::string     attachmentName;

        Entity             sceneAnchor = INVALID_ENTITY;
        Entity             root        = INVALID_ENTITY;
        scene::Composition prefab;
        std::string        fileName;
        std::string        openedName;
        std::string        pendingDiscard;
        std::size_t        revision      = 0;
        std::size_t        savedRevision = 0;
        std::size_t        nextRevision  = 1;
        std::vector<Edit>  history;
        std::size_t        cursor = 0;

        bool                hierarchy = false;
        std::string         search;
        std::vector<Entity> objects;
        std::size_t         page           = 0;
        Entity              revealed       = INVALID_ENTITY;
        float               refreshSeconds = 0;
    };
} // namespace gts::tools
