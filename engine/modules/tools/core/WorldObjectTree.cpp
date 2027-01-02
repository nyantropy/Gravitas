#include "WorldObjectTree.h"

#include <algorithm>
#include <utility>
#include "BoundsComponent.h"
#include "ECSWorld.h"
#include "EngineToolSelectionHelpers.h"
#include "HiddenVisualComponent.h"
#include "HierarchyComponent.h"
#include "PointLightComponent.h"
#include "SceneComposition.h"
#include "ToolEntityLabelComponent.h"
#include "ToolPane.h"
#include "ToolPrefabAnchorComponent.h"
#include "ToolStringUtils.h"
#include "TransformComponent.h"
#include "TransformHierarchyHelpers.h"

namespace gts::tools
{
    namespace
    {
        // Bound retained widget work even when a procedural scene contains thousands of tiles.
        constexpr std::size_t pageSize = 32;
        // The generated collection is a view, never an entity or a transform parent.
        constexpr Entity generatedFolder = INVALID_ENTITY;
    } // namespace

    ObjectTreeBookmark WorldObjectTree::bookmark(const ECSWorld& world, Entity root, Entity selection) const
    {
        ObjectTreeBookmark result;
        result.search    = search;
        result.generated = expanded.contains(generatedFolder.id);
        if (root == INVALID_ENTITY)
            return result;
        const auto pathTo = [&](Entity entity) -> std::optional<ObjectTreeBookmark::Path>
        {
            ObjectTreeBookmark::Path path;
            while (entity != root)
            {
                if (!world.hasComponent<HierarchyComponent>(entity))
                    return std::nullopt;
                const auto& link = world.getComponent<HierarchyComponent>(entity);
                if (link.ownedAttachmentName.empty())
                    return std::nullopt;
                path.push_back(link.ownedAttachmentName);
                entity = link.parent;
            }
            std::ranges::reverse(path);
            return path;
        };
        result.selection = pathTo(selection);
        for (const auto id : expanded)
            if (auto path = pathTo(Entity{id}))
                result.expanded.push_back(std::move(*path));
        return result;
    }

    Entity WorldObjectTree::restore(const ECSWorld& world, Entity root, const ObjectTreeBookmark& bookmark)
    {
        openDocument(INVALID_ENTITY, false);
        filter(bookmark.search);
        if (bookmark.generated)
            expanded.insert(generatedFolder.id);
        const auto resolve = [&](const ObjectTreeBookmark::Path& path)
        {
            Entity entity = root;
            for (const auto& part : path)
            {
                if (entity == INVALID_ENTITY)
                    break;
                entity = transform::findAttachment(world, entity, part);
            }
            return entity;
        };
        for (const auto& path : bookmark.expanded)
        {
            const auto entity = resolve(path);
            if (entity != INVALID_ENTITY)
                expanded.insert(entity.id);
        }
        return bookmark.selection ? resolve(*bookmark.selection) : INVALID_ENTITY;
    }

    void WorldObjectTree::filter(const std::string& query)
    {
        search = query;
        collapsedMatches.clear();
        page = 0;
    }

    void WorldObjectTree::toggle(Entity entity)
    {
        auto& branches = search.empty() ? expanded : collapsedMatches;
        if (!branches.erase(entity.id))
            branches.insert(entity.id);
    }

    void WorldObjectTree::openDocument(Entity root, bool keepSearch)
    {
        expanded.clear();
        collapsedMatches.clear();
        if (root != INVALID_ENTITY)
            expanded.insert(root.id);
        if (!keepSearch)
            filter({});
        page = 0;
    }

    std::size_t WorldObjectTree::pageCount() const
    {
        return std::max<std::size_t>(1, (rows.size() + pageSize - 1) / pageSize);
    }

    bool WorldObjectTree::hasExpiredRows(const ECSWorld& world) const
    {
        const auto first = page * pageSize;
        for (auto i = first; i < std::min(first + pageSize, rows.size()); ++i)
            if (rows[i].entity != generatedFolder && !world.hasComponent<TransformComponent>(rows[i].entity))
                return true;
        return false;
    }

    void WorldObjectTree::append(const ECSWorld& world, Entity entity, Entity anchor, std::size_t depth)
    {
        if (!entitySelectable(world, entity) || isToolInternalEntity(world, entity) ||
            selectionProxyTarget(world, entity) != INVALID_ENTITY)
            return;

        const bool filtering = !search.empty();
        const bool open      = filtering ? !collapsedMatches.contains(entity.id) : expanded.contains(entity.id);
        const auto index     = rows.size();
        rows.push_back({entity, anchor, depth, depth == 0 && anchor != INVALID_ENTITY, open});
        if (world.hasComponent<HierarchyComponent>(entity))
        {
            for (const Entity child : world.getComponent<HierarchyComponent>(entity).children)
            {
                if (!world.hasComponent<TransformComponent>(child))
                    continue;
                if (!world.hasComponent<scene::CompositionNodeComponent>(child) &&
                    !world.hasComponent<ToolEntityLabelComponent>(child))
                    continue;
                rows[index].expandable = true;
                if (open || filtering)
                    append(world, child, anchor, depth + 1);
            }
        }
        if (!filtering)
            return;

        // Keep ancestors for context, even when only a grandchild matches.
        const bool descendants = rows.size() > index + 1;
        if (!descendants && !toolui::matchesSearch(entityDisplayName(world, entity), search) &&
            !toolui::matchesSearch(entityCategory(world, entity), search))
        {
            rows.pop_back();
            return;
        }
        rows[index].expandable = descendants;
        if (!open)
            rows.resize(index + 1);
    }

    void WorldObjectTree::refresh(ECSWorld& world, Entity root, Entity selection, bool reveal)
    {
        rows.clear();
        std::erase_if(expanded,
                      [&](EntityId id)
                      {
                          return id != generatedFolder.id && !world.hasComponent<TransformComponent>(Entity{id});
                      });
        if (reveal && selection != INVALID_ENTITY)
        {
            for (auto parent = parentOf(world, selection); parent != INVALID_ENTITY; parent = parentOf(world, parent))
                expanded.insert(parent.id);
            if (isGeneratedObject(world, selection))
                expanded.insert(generatedFolder.id);
        }

        // Keep scene placements in their original order when opening one for editing.
        if (root != INVALID_ENTITY && !world.hasComponent<ToolPrefabAnchorComponent>(parentOf(world, root)))
            append(world, root, INVALID_ENTITY, 0);
        world.forEachNonstructural<const ToolPrefabAnchorComponent, const TransformComponent>(
            [&](Entity anchor, const ToolPrefabAnchorComponent& prefab, const TransformComponent&)
            {
                const Entity placement = transform::findAttachment(world, anchor, prefab.name);
                if (placement != INVALID_ENTITY)
                    append(world, placement, placement == root ? INVALID_ENTITY : anchor, 0);
            });

        const bool open =
            search.empty() ? expanded.contains(generatedFolder.id) : !collapsedMatches.contains(generatedFolder.id);
        std::vector<Entity> generated;
        bool                hasGenerated = false;
        world.forEachNonstructural<const ToolEntityLabelComponent, const TransformComponent>(
            [&](Entity entity, const ToolEntityLabelComponent&, const TransformComponent&)
            {
                const Entity parent = parentOf(world, entity);
                if (entity == root || world.hasComponent<scene::CompositionNodeComponent>(entity) ||
                    world.hasComponent<scene::CompositionNodeComponent>(parent) ||
                    world.hasComponent<ToolEntityLabelComponent>(parent) ||
                    world.hasComponent<ToolPrefabAnchorComponent>(parent))
                    return;
                if (!world.hasComponent<ToolGeneratedComponent>(entity))
                {
                    append(world, entity, INVALID_ENTITY, 0);
                    return;
                }
                if (!entitySelectable(world, entity) || isToolInternalEntity(world, entity))
                    return;
                hasGenerated = true;
                if (open || !search.empty())
                    generated.push_back(entity);
            });

        if (hasGenerated)
        {
            const auto index = rows.size();
            rows.push_back({generatedFolder, INVALID_ENTITY, 0, true, open});
            for (const Entity entity : generated)
                append(world, entity, INVALID_ENTITY, 1);
            if (rows.size() == index + 1 && !search.empty())
            {
                if (toolui::matchesSearch("Autogenerated", search))
                    rows[index].expandable = false;
                else
                    rows.pop_back();
            }
            else if (!open)
                rows.resize(index + 1);
        }

        if (reveal && selection != INVALID_ENTITY)
        {
            const auto found = std::ranges::find(rows, selection, &Row::entity);
            if (found != rows.end())
                page = static_cast<std::size_t>(found - rows.begin()) / pageSize;
        }
        page = std::min(page, pageCount() - 1);
    }

    std::vector<Entity> WorldObjectTree::range(Entity first, Entity last) const
    {
        auto begin = std::ranges::find(rows, first, &Row::entity);
        auto end   = std::ranges::find(rows, last, &Row::entity);
        if (begin == rows.end() || end == rows.end())
            return {last};
        if (begin > end)
            std::swap(begin, end);
        std::vector<Entity> result;
        for (auto it = begin; it <= end; ++it)
            if (it->entity != last)
                result.push_back(it->entity);
        result.push_back(last);
        return result;
    }

    void WorldObjectTree::fillView(const ECSWorld&                     world,
                                   Entity                              selection,
                                   const std::unordered_set<EntityId>& represented,
                                   ToolShellView&                      view) const
    {
        view.hierarchySearch    = search;
        view.objectCount        = rows.size();
        view.pages              = pageCount();
        view.page               = page;
        const std::size_t first = page * pageSize;
        for (std::size_t i = first; i < std::min(first + pageSize, rows.size()); ++i)
        {
            const auto&  object = rows[i];
            const Entity entity = object.entity;
            auto&        row    = view.objects.emplace_back();
            row.entity          = entity;
            row.depth           = object.depth;
            row.expandable      = object.expandable;
            row.expanded        = object.expanded;
            if (entity == generatedFolder)
            {
                row.primary = "Autogenerated";
                row.kind    = ObjectKind::Generated;
                continue;
            }

            row.selected = entity == selection;
            row.primary  = entityDisplayName(world, entity);
            if (world.hasComponent<rendering::HiddenVisualComponent>(entity))
                row.primary = "[hidden] " + row.primary;
            if (object.anchor != INVALID_ENTITY)
                row.prefab = world.getComponent<ToolPrefabAnchorComponent>(object.anchor).name;

            using Node = scene::CompositionNodeComponent;
            using Kind = Node::Kind;
            if (object.anchor != INVALID_ENTITY && row.depth == 0)
                row.kind = ObjectKind::Prefab;
            else if (world.hasComponent<Node>(entity))
            {
                switch (world.getComponent<Node>(entity).kind)
                {
                case Kind::Group:
                    row.kind = ObjectKind::Group;
                    break;
                case Kind::Visual:
                    row.kind = ObjectKind::Mesh;
                    break;
                case Kind::Light:
                    row.kind = ObjectKind::Light;
                    break;
                case Kind::Effect:
                    row.kind = ObjectKind::Effect;
                    break;
                case Kind::Terrain:
                    row.kind = ObjectKind::Terrain;
                    break;
                case Kind::WaterSurface:
                    row.kind = ObjectKind::WaterSurface;
                    break;
                case Kind::Watercourse:
                    row.kind = ObjectKind::Watercourse;
                    break;
                case Kind::Waterfall:
                    row.kind = ObjectKind::Waterfall;
                    break;
                case Kind::Prefab:
                    row.kind = ObjectKind::Prefab;
                    break;
                }
            }
            else if (world.hasComponent<PointLightComponent>(entity))
                row.kind = ObjectKind::Light;
            else if (object.expandable && !world.hasComponent<BoundsComponent>(entity))
                row.kind = ObjectKind::Group;
            else
                row.kind = ObjectKind::Mesh;
            if (row.kind != ObjectKind::Prefab && represented.contains(entity.id))
                row.kind = ObjectKind::Actor;
        }
    }
} // namespace gts::tools
