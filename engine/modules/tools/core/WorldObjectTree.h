#pragma once

#include <cstddef>
#include <string>
#include <unordered_set>
#include <vector>

#include "Entity.h"

class ECSWorld;

namespace gts::tools
{
    struct ToolShellView;

    class WorldObjectTree
    {
        public:
        void filter(const std::string& query);
        void toggle(Entity entity);
        void openDocument(Entity root, bool keepSearch);
        void refresh(ECSWorld& world, Entity root, Entity selection, bool reveal);
        void fillView(const ECSWorld&                     world,
                      Entity                              selection,
                      const std::unordered_set<EntityId>& represented,
                      ToolShellView&                      view) const;
        bool hasExpiredRows(const ECSWorld& world) const;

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
