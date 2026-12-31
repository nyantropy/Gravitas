#pragma once

#include <cstddef>
#include <string>
#include <optional>
#include <unordered_set>
#include <vector>

#include "Entity.h"

class ECSWorld;

namespace gts::tools
{
    struct ToolShellView;

    struct ObjectTreeBookmark
    {
        using Path = std::vector<std::string>;
        std::optional<Path> selection;
        std::vector<Path>   expanded;
        std::string         search;
        bool                generated = false;
    };

    class WorldObjectTree
    {
        public:
        ObjectTreeBookmark  bookmark(const ECSWorld& world, Entity root, Entity selection) const;
        Entity              restore(const ECSWorld& world, Entity root, const ObjectTreeBookmark& bookmark);
        void                filter(const std::string& query);
        void                toggle(Entity entity);
        void                openDocument(Entity root, bool keepSearch);
        void                refresh(ECSWorld& world, Entity root, Entity selection, bool reveal);
        void                fillView(const ECSWorld&                     world,
                                     Entity                              selection,
                                     const std::unordered_set<EntityId>& represented,
                                     ToolShellView&                      view) const;
        std::vector<Entity> range(Entity first, Entity last) const;
        bool                hasExpiredRows(const ECSWorld& world) const;

        std::size_t page = 0;

        private:
        struct Row
        {
            Entity      entity;
            Entity      anchor;
            std::size_t depth;
            bool        expandable;
            bool        expanded;
        };

        void        append(const ECSWorld& world, Entity entity, Entity anchor, std::size_t depth);
        std::size_t pageCount() const;

        std::string                  search;
        std::vector<Row>             rows;
        std::unordered_set<EntityId> expanded;
        std::unordered_set<EntityId> collapsedMatches;
    };
} // namespace gts::tools
