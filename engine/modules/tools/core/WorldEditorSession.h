#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "VisualPrefab.h"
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
        enum class Operation
        {
            Transform,
            Add,
            Remove,
            Update
        };
        struct Edit
        {
            Operation                   operation        = Operation::Transform;
            std::size_t                 partIndex        = 0;
            std::size_t                 previousRevision = 0;
            std::size_t                 revision         = 0;
            Entity                      target           = INVALID_ENTITY;
            rendering::VisualPrefabPart part;
            rendering::VisualPrefabPart updated;
            std::string                 attachment;
            TransformComponent          before;
            TransformComponent          after;
        };

        void record(Edit edit);
        void apply(const EcsControllerContext& ctx, const Edit& edit, bool forward, EngineToolStateComponent& state);
        struct Selection
        {
            rendering::VisualPrefabPart*       part       = nullptr;
            rendering::VisualPrefabAttachment* attachment = nullptr;
        };
        Selection       selection(const ECSWorld& world, Entity entity);
        void            capturePart(const ECSWorld& world, rendering::VisualPrefabPart& part) const;
        PrefabInspector inspector;
        bool            details = false;
        std::string     attachmentName;

        Entity                  sceneAnchor = INVALID_ENTITY;
        Entity                  root = INVALID_ENTITY;
        rendering::VisualPrefab prefab;
        std::string             fileName;
        std::string             openedName;
        std::string             pendingDiscard;
        std::size_t             revision      = 0;
        std::size_t             savedRevision = 0;
        std::size_t             nextRevision  = 1;
        std::vector<Edit>       history;
        std::size_t             cursor = 0;

        bool                hierarchy = false;
        std::string         search;
        std::vector<Entity> objects;
        std::size_t         page           = 0;
        Entity              revealed       = INVALID_ENTITY;
        float               refreshSeconds = 0;
    };
} // namespace gts::tools
