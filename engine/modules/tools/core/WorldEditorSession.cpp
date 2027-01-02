#include "CameraFit.h"
#include "RenderingControllerContext.h"
#include "EngineToolCameraStateComponent.h"
#include "EngineToolWorkspaceComponent.h"
#include "VisualAsset.h"
#include "WorldEditorSession.h"
#include "PrefabSelection.h"

#include <algorithm>
#include <filesystem>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <unordered_set>
#include <utility>
#include <variant>

#include "ActiveCameraViewStateComponent.h"
#include "AssetManifest.h"
#include "BoundsComponent.h"
#include "CameraDescriptionComponent.h"
#include "ToolSceneReloadComponent.h"
#include "ColliderComponent.h"
#include "ColliderInspector.h"
#include "DebugDrawSettingsComponent.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EngineGizmoStateComponent.h"
#include "EngineToolRaycast.h"
#include "EngineToolSelectionHelpers.h"
#include "EngineToolStateComponent.h"
#include "GtsPaths.h"
#include "HierarchyComponent.h"
#include "TimeContext.h"
#include "ToolCommand.h"
#include "ToolPane.h"
#include "ToolEntityLabelComponent.h"
#include "ToolPrefabAnchorComponent.h"
#include "TransformDirtyHelpers.h"
#include "TransformHierarchyHelpers.h"
#include "TransformMatrixHelpers.h"
#include "UiDropdownWidget.h"
#include "VisualTint.h"
#include "VisualVisibility.h"
#include "HiddenVisualComponent.h"

namespace gts::tools
{
    namespace
    {
        std::filesystem::path projectResources()
        {
            return GtsPaths::getProjectRoot() / "resources";
        }

        std::unordered_set<EntityId> proxyTargets(ECSWorld& world)
        {
            std::unordered_set<EntityId> targets;
            world.forEachNonstructural<const ToolSelectionProxyComponent>(
                [&](Entity entity, const ToolSelectionProxyComponent&)
                {
                    const auto target = selectionProxyTarget(world, entity);
                    if (target != INVALID_ENTITY)
                        targets.insert(target.id);
                });
            return targets;
        }

        void requireNodeName(const std::string& name)
        {
            if (name.find_first_not_of(" \t\r\n") == std::string::npos)
                throw std::runtime_error("Enter an object name");
        }

        std::string uniqueName(const ECSWorld& world, Entity parent, const std::string& base)
        {
            std::string name = base;
            for (int i = 2; transform::findAttachment(world, parent, name) != INVALID_ENTITY; ++i)
                name = base + " " + std::to_string(i);
            return name;
        }

        Entity prefabAnchor(ECSWorld& world, const std::string& name)
        {
            Entity      result = INVALID_ENTITY;
            std::size_t count  = 0;
            world.forEach<ToolPrefabAnchorComponent, TransformComponent>(
                [&](Entity entity, const ToolPrefabAnchorComponent& link, const TransformComponent&)
                {
                    if (link.name == name)
                    {
                        ++count;
                        result = entity;
                    }
                });
            if (count > 1)
                throw std::runtime_error("Multiple scene anchors for " + name);
            return count == 1 ? result : INVALID_ENTITY;
        }

        Entity spawnDocument(const EcsControllerContext& ctx,
                             const scene::Composition&   document,
                             Entity                      anchor,
                             const assets::AssetCatalog& catalog)
        {
            auto&        world = ctx.world;
            const Entity root  = document.instantiate(ctx, catalog);
            try
            {
                if (anchor != INVALID_ENTITY)
                    physics::validateColliderHierarchy(world, root, anchor, document.placement);
                world.addComponent(root, ToolEntityLabelComponent{document.name, "Prefab"});
            }
            catch (...)
            {
                world.destroyEntity(root);
                throw;
            }
            return root;
        }

        void replaceChild(ECSWorld& world, Entity parent, const std::string& name, Entity replacement)
        {
            const Entity previous = transform::findAttachment(world, parent, name);
            if (previous != INVALID_ENTITY)
                world.destroyEntity(previous);
            transform::attachOwnedChild(world, replacement, parent, name);
        }

        void select(EngineToolStateComponent& state, Entity entity, std::string message)
        {
            state.selection.clear();
            state.selectedEntity  = entity;
            state.selectionSource = EngineToolSelectionSource::Hierarchy;
            state.status          = std::move(message);
        }
    } // namespace

    const assets::AssetCatalog& WorldEditorSession::catalog()
    {
        if (!editCatalog)
            editCatalog = std::make_shared<assets::AssetCatalog>(projectResources());
        return *editCatalog;
    }

    void WorldEditorSession::rescaleWater(ECSWorld& world, Entity entity, const scene::Node* node)
    {
        if (node)
            if (const auto* water = std::get_if<scene::Water>(&node->source))
                water->apply(world, entity, catalog());
        const auto* link     = node ? std::get_if<scene::PrefabReference>(&node->source) : nullptr;
        const auto& children = link ? link->definition->children : node ? node->children : draft->content.children;
        for (const auto& child : children)
            rescaleWater(world, transform::findAttachment(world, entity, child.name), &child);
    }

    scene::Node* WorldEditorSession::findNode(const ECSWorld& world, Entity entity, NodePath* path)
    {
        if (root == INVALID_ENTITY || entity == root || !world.hasComponent<HierarchyComponent>(entity))
            return nullptr;

        const auto& link = world.getComponent<HierarchyComponent>(entity);
        if (link.ownedAttachmentName.empty())
            return nullptr;

        auto* siblings = &draft->content.children;
        if (link.parent != root)
        {
            auto* parent = findNode(world, link.parent, path);
            if (!parent)
                return nullptr;
            siblings = &parent->children;
        }
        const auto node = std::ranges::find(*siblings, link.ownedAttachmentName, &scene::Node::name);
        if (node == siblings->end())
            return nullptr;
        if (path)
            path->push_back(node->name);
        return &*node;
    }

    void WorldEditorSession::record(CompositionEdit edit)
    {
        // Live scene edits share the undo stack but do not change the prefab's save point.
        markerPreview.reset();
        planes.choices.clear();
        gridEditor.invalidate();
        procedural.dirty           = true;
        const bool changesDocument = !edit.liveTarget;
        draft->history.record(std::move(edit), changesDocument);
        refreshSeconds = 0;
    }

    std::shared_ptr<CompositionDocument> WorldEditorSession::currentDocument() const
    {
        return draft;
    }

    void WorldEditorSession::resetViewportForDocument(const std::string& definitionId)
    {
        markerPreview.reset();
        planes.choices.clear();
        gridEditor.invalidate();
        procedural.dirty = true;
        if (definitionId == draft->definitionId)
            return;
        gridFocus.clear();
        gridEditor = {};
        planes     = {};
        slice      = {};
    }

    void WorldEditorSession::mount(const EcsControllerContext&          ctx,
                                   EngineToolStateComponent&            state,
                                   std::shared_ptr<CompositionDocument> next,
                                   bool                                 anchored)
    {
        auto&      world  = ctx.world;
        const auto anchor = anchored ? prefabAnchor(world, next->definitionId) : INVALID_ENTITY;
        if (anchored)
            CompositionDocument::validate(next->content, *markerCatalog);
        const auto replacement = spawnDocument(ctx, next->content, anchor, catalog());
        if (anchor != INVALID_ENTITY)
            replaceChild(world, anchor, next->definitionId, replacement);
        if (sceneAnchor == INVALID_ENTITY && world.hasComponent<TransformComponent>(root))
            world.destroyEntity(root);
        resetViewportForDocument(next->definitionId);
        draft = std::move(next);
        draft->history.forgetTransient();
        liveTargets.clear();
        root                 = replacement;
        sceneAnchor          = anchor;
        revealed             = INVALID_ENTITY;
        const auto selection = tree.restore(world, root, draft->bookmark);
        if (!draft->bookmark.selection && draft->bookmark.expanded.empty())
            tree.openDocument(root, false);
        select(state, selection == INVALID_ENTITY ? root : selection, draft->content.name);
        state.editingRoot = root;
        for (const auto& path : draft->selectedRoots)
        {
            auto entity = root;
            for (const auto& part : path)
                entity = transform::findAttachment(world, entity, part);
            if (entity != INVALID_ENTITY)
                state.selection.push_back(entity);
        }
        if (!state.selection.empty())
            state.selectedEntity = state.selection.back();
        refreshSeconds = 0;
    }

    void WorldEditorSession::leaveWorld(ECSWorld& world)
    {
        if (editCatalog)
            inspector.waterEditor.cancel(world, *editCatalog);
        inspector.waterEditor = {};
        gridDisplay.clear(world);
        procedural.clear(world);
        gridEditor = {};
        slice      = {};
        slice.publish(world);
        finishStroke(world);
        if (world.hasAny<EngineToolStateComponent>())
            draft->bookmark = tree.bookmark(world, root, world.getSingleton<EngineToolStateComponent>().selectedEntity);
        clearAssetPreview(world);
        slopes.reset();
        placing = INVALID_ENTITY;
        for (const auto entity : hidden)
            if (world.hasComponent<rendering::HiddenVisualComponent>(entity))
                rendering::setVisualVisible(world, entity, true);
        hidden.clear();
    }

    void WorldEditorSession::syncScene(ECSWorld& world, EngineToolStateComponent& state)
    {
        if (sceneAnchor != INVALID_ENTITY && transform::findAttachment(world, sceneAnchor, draft->openedId) != root)
        {
            gridDisplay.clear(world);
            procedural.clear(world);
            auto markers          = std::move(markerCatalog);
            *this                 = WorldEditorSession{};
            markerCatalog         = std::move(markers);
            state.selectedEntity  = INVALID_ENTITY;
            state.selectionSource = EngineToolSelectionSource::None;
            state.status          = "Scene placement unloaded";
        }
        state.editingRoot = root;
        if (!world.hasAny<EngineGizmoStateComponent>())
            return;
        auto&        gizmo  = world.getSingleton<EngineGizmoStateComponent>();
        const Entity entity = std::exchange(gizmo.completedEntity, INVALID_ENTITY);
        if (entity == INVALID_ENTITY || !world.hasComponent<TransformComponent>(entity))
            return;
        const auto& before    = gizmo.dragStart;
        const auto  unchanged = [&](const TransformComponent& after)
        {
            return before.position == after.position && before.rotation == after.rotation &&
                   before.scale == after.scale;
        };
        if (gizmo.dragShape)
        {
            const auto      selection = std::exchange(gizmo.dragShape, 0u);
            CompositionEdit edit;
            auto*           node = findNode(world, entity, &edit.path);
            if (!node || !world.hasComponent<ColliderComponent>(entity))
                return;
            const auto& shapes = world.getComponent<ColliderComponent>(entity).shapes;
            if (selection > shapes.size())
                return;
            const auto after = shapes[selection - 1].localBoundsTransform();
            if (unchanged(after))
                return;
            edit.change     = ColliderEdit{node->colliders, shapes, selection, selection};
            node->colliders = shapes;
            record(std::move(edit));
            state.status = "Edited collider  |  " + node->name;
            return;
        }
        auto& after = world.getComponent<TransformComponent>(entity);
        if (const auto* node = findNode(world, entity); node && node->marker)
        {
            try
            {
                snapMarker(world, entity, *node->marker, after);
            }
            catch (const std::exception& error)
            {
                after        = before;
                state.status = error.what();
            }
            transform::markDirty(world, entity);
        }
        if (unchanged(after))
            return;

        const auto completed = after;
        if (before.scale != completed.scale)
        {
            const auto* selected = findNode(world, entity);
            if (selected || entity == root)
            {
                try
                {
                    rescaleWater(world, entity, selected);
                }
                catch (const std::exception& error)
                {
                    world.getComponent<TransformComponent>(entity) = before;
                    transform::markDirty(world, entity);
                    rescaleWater(world, entity, selected);
                    state.status = error.what();
                    return;
                }
            }
        }
        CompositionEdit edit;
        edit.change = TransformEdit{before, completed};
        if (entity == root)
            draft->content.placement = completed;
        else if (auto* node = findNode(world, entity, &edit.path))
            node->local = completed;
        else
        {
            edit.path.clear();
            edit.liveTarget = liveTargets.size();
            liveTargets.push_back(entity);
        }

        state.status =
            entityDisplayName(world, entity) + (!edit.liveTarget ? "  |  Document changed" : "  |  Live edit");
        record(std::move(edit));
    }

    void WorldEditorSession::apply(const EcsControllerContext& ctx,
                                   const CompositionEdit&      edit,
                                   bool                        forward,
                                   EngineToolStateComponent&   state)
    {
        refreshSeconds = 0;
        markerPreview.reset();
        planes.choices.clear();
        gridEditor.invalidate();
        procedural.dirty = true;
        if (!std::holds_alternative<TransformEdit>(edit.change))
            parentChoices.clear();

        auto& world = ctx.world;
        if (const auto* replacement = std::get_if<DocumentEdit>(&edit.change))
        {
            replaceDocument(ctx,
                            state,
                            forward ? replacement->after : replacement->before,
                            forward ? replacement->selection : replacement->previous,
                            replacement->branch);
            if (!forward)
                for (const auto& path : replacement->previousRoots)
                {
                    Entity item = root;
                    for (const auto& name : path)
                        item = transform::findAttachment(world, item, name);
                    state.selection.push_back(item);
                }
            return;
        }
        if (const auto* name = std::get_if<NameEdit>(&edit.change))
        {
            draft->content.name                                     = forward ? name->after : name->before;
            world.getComponent<ToolEntityLabelComponent>(root).name = draft->content.name;
            select(state, root, "Renamed to " + draft->content.name);
            return;
        }
        const auto parentFor = [&](const NodePath& path)
        {
            Entity parent = root;
            for (std::size_t i = 0; i + 1 < path.size(); ++i)
            {
                parent = transform::findAttachment(world, parent, path[i]);
                if (parent == INVALID_ENTITY)
                    throw std::runtime_error("Missing parent: " + path[i]);
            }
            return parent;
        };
        const auto childrenOf = [&](Entity parent) -> std::vector<scene::Node>&
        {
            if (parent == root)
                return draft->content.children;
            auto* node = findNode(world, parent);
            if (!node)
                throw std::runtime_error("Parent is outside the active document");
            return node->children;
        };
        const auto*  relocation = std::get_if<RelocationEdit>(&edit.change);
        const auto&  path       = relocation && !forward ? relocation->destination : edit.path;
        const Entity parent     = parentFor(path);

        if (const auto* subtree = std::get_if<SubtreeEdit>(&edit.change))
        {
            auto&       siblings = childrenOf(parent);
            const auto  position = siblings.begin() + edit.siblingIndex;
            const auto& node     = subtree->node;
            if (subtree->adding == forward)
            {
                requireNodeName(node.name);
                if (transform::findAttachment(world, parent, node.name) != INVALID_ENTITY)
                    throw std::runtime_error("A sibling already uses this name");
                const Entity added = node.instantiate(ctx, parent, catalog());
                siblings.insert(position, node);
                select(state, added, "Added " + node.name);
            }
            else
            {
                world.destroyEntity(transform::findAttachment(world, parent, node.name));
                siblings.erase(position);
                auto removed = path;
                if (removed.empty())
                    removed.push_back(node.name);
                draft->redirectTargets(removed, std::nullopt);
                select(state, parent, "Removed " + node.name);
            }
            return;
        }

        if (const auto* group = std::get_if<GroupEdit>(&edit.change))
        {
            auto& slot    = childrenOf(parent).at(edit.siblingIndex);
            auto  grouped = edit.path;
            grouped.insert(grouped.end() - 1, group->name);
            if (forward)
            {
                scene::Node folder;
                folder.name = group->name;
                if (group->sibling)
                    folder.children.push_back(*group->sibling);
                const auto child = transform::findAttachment(world, parent, slot.name);
                const auto added = folder.instantiate(ctx, parent, catalog());
                transform::attachOwnedChild(world, child, added, slot.name);
                folder.children.insert(folder.children.begin(), std::move(slot));
                slot = std::move(folder);
                draft->redirectTargets(edit.path, grouped);
                revealed = INVALID_ENTITY;
                select(state,
                       group->sibling ? transform::findAttachment(world, added, group->sibling->name) : child,
                       "Grouped in " + slot.name);
            }
            else
            {
                const auto folder = transform::findAttachment(world, parent, slot.name);
                auto       node   = std::move(slot.children.front());
                const auto child  = transform::findAttachment(world, folder, node.name);
                transform::attachOwnedChild(world, child, parent, node.name);
                world.destroyEntity(folder);
                slot = std::move(node);
                draft->redirectTargets(grouped, edit.path);
                select(state, child, "Ungrouped " + slot.name);
            }
            return;
        }

        Entity entity = edit.liveTarget ? liveTargets.at(*edit.liveTarget) : INVALID_ENTITY;
        if (entity == INVALID_ENTITY)
            entity = path.empty() ? root : transform::findAttachment(world, parent, path.back());
        if (!world.hasComponent<TransformComponent>(entity))
            throw std::runtime_error("The edited object no longer exists");

        auto*       node     = findNode(world, entity);
        const auto* movement = relocation ? &relocation->transform : std::get_if<TransformEdit>(&edit.change);
        if (movement)
        {
            const auto&  pose        = forward ? movement->after : movement->before;
            const auto&  destination = relocation && forward ? relocation->destination : edit.path;
            const Entity newParent   = relocation ? parentFor(destination) : parentOf(world, entity);
            physics::validateColliderHierarchy(world, entity, newParent, pose);
            if (relocation)
            {
                const auto& name     = destination.back();
                auto&       siblings = childrenOf(parent);
                const auto  index    = node - siblings.data();
                transform::attachOwnedChild(world, entity, newParent, name);
                node->name = name;
                draft->redirectTargets(path, destination);
                if (parent != newParent)
                {
                    auto moved = std::move(*node);
                    siblings.erase(siblings.begin() + index);
                    // Removing a sibling may have moved the new parent's storage.
                    auto&      children = childrenOf(newParent);
                    const auto position = forward ? children.end() : children.begin() + edit.siblingIndex;
                    node                = &*children.insert(position, std::move(moved));
                }
            }

            auto&      target   = world.getComponent<TransformComponent>(entity);
            const auto previous = target;
            target.position     = pose.position;
            target.rotation     = pose.rotation;
            target.scale        = pose.scale;
            transform::markDirty(world, entity);
            if ((node || entity == root) && !relocation && previous.scale != pose.scale)
            {
                try
                {
                    rescaleWater(world, entity, node);
                }
                catch (...)
                {
                    world.getComponent<TransformComponent>(entity) = previous;
                    transform::markDirty(world, entity);
                    rescaleWater(world, entity, node);
                    throw;
                }
            }
            if (node)
                node->local = pose;
            else if (entity == root)
                draft->content.placement = pose;
            select(state, entity, entityDisplayName(world, entity));
            return;
        }

        if (const auto* collision = std::get_if<ColliderEdit>(&edit.change))
        {
            node->setColliders(world, entity, catalog(), forward ? collision->after : collision->before);
            const auto selection = forward ? collision->selection : collision->previousSelection;
            debugdraw::ensureSettings(world).colliderHighlight = {selection, entity, {}};
            select(state, entity, "Edited colliders  |  " + node->name);
            return;
        }

        const auto& change = std::get<SourceEdit>(edit.change);
        const auto& source = forward ? change.after : change.before;
        if (const auto* visual = std::get_if<scene::Visual>(&source))
        {
            const auto& previous = std::get<scene::Visual>(node->source);
            if (visual->modelId != previous.modelId)
            {
                const Entity replacement = visual->instantiate(ctx, node->local, catalog(), node->colliders, parent);
                for (const auto& child : node->children)
                {
                    const Entity attached = transform::findAttachment(world, entity, child.name);
                    transform::attachOwnedChild(world, attached, replacement, child.name);
                }
                replaceChild(world, parent, node->name, replacement);
                world.addComponent(replacement,
                                   scene::CompositionNodeComponent{scene::CompositionNodeComponent::Kind::Visual,
                                                                   {},
                                                                   node->marker ? node->marker->id : std::string{}});
                entity = replacement;
            }
            else if (visual->unlit != previous.unlit || visual->appearance != previous.appearance)
                visual->prepare(ctx, catalog()).applyMaterial(world, entity);
            else
                rendering::setVisualTint(world, entity, glm::vec4(visual->tint, 1));
        }
        else if (const auto* water = std::get_if<scene::Water>(&source))
            water->apply(world, entity, catalog(), std::get_if<scene::Water>(&node->source));
        else if (const auto* terrain = std::get_if<scene::Terrain>(&source))
            terrain->apply(world, entity, parent);
        else if (const auto* light = std::get_if<PointLightComponent>(&source))
            world.addComponent(entity, *light);
        else
            std::get<scene::Effect>(source).apply(world, entity, catalog());
        node->source = source;
        select(state, entity, "Updated " + node->name);
    }

    void WorldEditorSession::place(const EcsControllerContext&        ctx,
                                   EngineToolStateComponent&          state,
                                   scene::Node                        node,
                                   const assets::AssetManifestBounds* bounds,
                                   std::optional<glm::vec3>           point)
    {
        auto& world = ctx.world;
        if (const auto* link = std::get_if<scene::PrefabReference>(&node.source); link)
        {
            if (link->id == draft->content.id || link->definition->references(draft->content.id))
            {
                state.status = "Cannot place a prefab inside itself";
                return;
            }
        }
        bool grounded = point.has_value();
        if (!point)
        {
            if (!world.hasAny<ActiveCameraViewStateComponent>() ||
                !world.getSingleton<ActiveCameraViewStateComponent>().valid)
            {
                state.status = "Activate a scene camera first";
                return;
            }
            const auto ray = buildToolPickRay(world.getSingleton<ActiveCameraViewStateComponent>(), 0.5f, 0.5f);
            if (!ray)
            {
                state.status = "Cannot place from this camera";
                return;
            }
            point = ray->origin + ray->direction * 3.0f;
            // A ray starting inside a prop reports distance zero. Keep looking for the floor below it.
            if (const auto surface = pickToolEntity(world, {*point, {0, -1, 0}}))
            {
                point->y -= surface->distance;
                grounded = true;
            }
        }
        const bool first = root == INVALID_ENTITY;
        try
        {
            const auto position = *point;
            glm::vec3  anchor{0};
            if (bounds)
            {
                anchor = (bounds->min + bounds->max) * 0.5f;
                if (grounded)
                    anchor.y = node.local.scale.y < 0 ? bounds->max.y : bounds->min.y;
            }
            if (first)
            {

                draft->content.placement.position = position;
                root                              = spawnDocument(ctx, draft->content, INVALID_ENTITY, catalog());
            }

            CompositionEdit edit;
            edit.siblingIndex = draft->content.children.size();
            node.name         = uniqueName(world, root, node.name);
            node.local.position =
                glm::vec3(glm::inverse(transform::resolvedWorldMatrix(world, root)) * glm::vec4(position, 1));
            node.local.position -= anchor * node.local.scale;
            if (std::holds_alternative<scene::Terrain>(node.source))
                node.local.position = {};
            edit.change = SubtreeEdit{std::move(node), true};
            apply(ctx, edit, true, state);
            record(std::move(edit));
            tree.filter({});
        }
        catch (const std::exception& error)
        {
            if (first && root != INVALID_ENTITY)
                world.destroyEntity(std::exchange(root, INVALID_ENTITY));
            state.status = error.what();
        }
    }

    WorldReload WorldEditorSession::requestReload(const EcsControllerContext& ctx, Entity selection) const
    {
        if (!ctx.engineCommands || !ctx.activeSceneName || ctx.activeSceneName->empty())
            throw std::runtime_error("No active scene to reload");

        auto&       world = ctx.world;
        WorldReload reload;
        reload.sceneName = *ctx.activeSceneName;
        reload.anchored  = sceneAnchor != INVALID_ENTITY;
        if (selection != INVALID_ENTITY && selection != root &&
            world.hasComponent<ToolPrefabAnchorComponent>(parentOf(world, selection)))
        {
            reload.selectedPlacement = world.getComponent<ToolPrefabAnchorComponent>(parentOf(world, selection)).name;
        }
        reload.tree = tree.bookmark(world, root, selection);
        if (world.hasAny<EngineToolCameraStateComponent>())
        {
            const auto& camera = world.getSingleton<EngineToolCameraStateComponent>();
            if (camera.active)
                reload.camera =
                    ToolCameraPose{world.getComponent<TransformComponent>(camera.toolCameraEntity).position,
                                   world.getComponent<CameraDescriptionComponent>(camera.toolCameraEntity).target};
        }

        // Load the editor document first so the host borrows exactly the revision World will edit.
        scene::CompositionLibrary library(projectResources());
        if (!draft->openedId.empty())
        {
            reload.planeKey    = planes.selected;
            reload.planeHeight = planes.manualHeight;
            reload.file        = draft->openedId;
            reload.destination = draft->path;
            const auto path    = library.catalog().resolve({assets::AssetKind::Prefab, draft->openedId}).path;
            reload.revision    = sourceRevision(path);
            reload.document    = library.load(path);
            CompositionDocument::validate(*reload.document, *markerCatalog);
            if (!reload.revision || reload.revision != sourceRevision(path))
                throw std::runtime_error(path.filename().string() + " changed during reload");
            try
            {
                const auto probe = spawnDocument(ctx, *reload.document, sceneAnchor, library.catalog());
                world.destroyEntity(probe);
            }
            catch (const std::exception& error)
            {
                throw std::runtime_error(path.filename().string() + ": " + error.what());
            }
        }
        std::unique_ptr<GtsSceneTransitionData> payload;
        if (world.hasAny<ToolSceneReloadComponent>())
            payload = world.getSingleton<ToolSceneReloadComponent>().prepare(ctx, library);
        ctx.engineCommands->requestChangeScene(reload.sceneName, std::move(payload));
        return reload;
    }

    void WorldEditorSession::reopen(const EcsControllerContext& ctx,
                                    EngineToolStateComponent&   state,
                                    const WorldReload&          reload)
    {
        if (!ctx.activeSceneName || *ctx.activeSceneName != reload.sceneName)
            return;
        auto& world = ctx.world;
        if (reload.camera)
            world.createSingleton<EngineToolCameraStateComponent>().resume = reload.camera;
        editCatalog.reset();
        markerPreview.reset();
        planes.choices.clear();
        gridEditor.invalidate();
        procedural.dirty = true;
        if (reload.document)
        {
            const auto anchor = reload.anchored ? prefabAnchor(world, reload.file) : INVALID_ENTITY;
            if (reload.anchored && anchor == INVALID_ENTITY)
                throw std::runtime_error("Scene placement no longer available: " + reload.file);
            root = reload.anchored ? transform::findAttachment(world, anchor, reload.file)
                                   : spawnDocument(ctx, *reload.document, INVALID_ENTITY, catalog());
            if (root == INVALID_ENTITY)
                throw std::runtime_error("Missing scene placement: " + reload.file);
            sceneAnchor         = anchor;
            draft->content      = *reload.document;
            draft->path         = reload.destination;
            draft->openedId     = reload.file;
            draft->definitionId = reload.file;
            planes.selected     = reload.planeKey;
            planes.manualHeight = reload.planeHeight;
            draft->revision     = reload.revision;
            draft->history.markSaved();
        }
        Entity selected = tree.restore(world, root, reload.tree);
        if (!reload.selectedPlacement.empty())
        {
            const auto anchor = prefabAnchor(world, reload.selectedPlacement);
            if (anchor != INVALID_ENTITY)
                selected = transform::findAttachment(world, anchor, reload.selectedPlacement);
        }
        state.status = "Reloaded " + reload.sceneName;
        if (selected != INVALID_ENTITY)
            select(state, selected, state.status);
    }

    void WorldEditorSession::replaceDocument(const EcsControllerContext& ctx,
                                             EngineToolStateComponent&   state,
                                             const scene::Composition&   content,
                                             const NodePath&             path,
                                             const NodePath&             branch)
    {
        auto& world        = ctx.world;
        auto  bookmark     = tree.bookmark(world, root, state.selectedEntity);
        bookmark.selection = path;
        Entity replacement = root;
        if (!branch.empty())
        {
            Entity      parent   = root;
            const auto* children = &content.children;
            for (size_t i = 0; i < branch.size(); ++i)
            {
                const auto& part = branch[i];
                const auto  node = std::ranges::find(*children, part, &scene::Node::name);
                if (node == children->end())
                    throw std::runtime_error("Missing grid branch " + part);
                if (i + 1 == branch.size())
                {
                    const auto          group = transform::findAttachment(world, parent, part);
                    std::vector<Entity> replacements;
                    try
                    {
                        replacements.reserve(node->children.size());
                        for (const auto& child : node->children)
                            replacements.push_back(child.instantiate(ctx, INVALID_ENTITY, catalog()));
                    }
                    catch (...)
                    {
                        for (auto entity : replacements)
                            world.destroyEntity(entity);
                        throw;
                    }
                    const auto previous = world.getComponent<HierarchyComponent>(group).children;
                    for (auto child : previous)
                        if (world.hasComponent<scene::CompositionNodeComponent>(child))
                            world.destroyEntity(child);
                    for (size_t j = 0; j < replacements.size(); ++j)
                        transform::attachOwnedChild(world, replacements[j], group, node->children[j].name);
                    break;
                }
                parent   = transform::findAttachment(world, parent, part);
                children = &node->children;
            }
        }
        else
        {
            replacement = spawnDocument(ctx, content, sceneAnchor, catalog());
            if (sceneAnchor != INVALID_ENTITY)
                replaceChild(world, sceneAnchor, draft->openedId, replacement);
            else if (world.hasComponent<TransformComponent>(root))
                world.destroyEntity(root);
        }
        markerPreview.reset();
        planes.choices.clear();
        gridEditor.invalidate();
        procedural.dirty = true;
        draft->content   = content;
        std::erase_if(draft->effectTargets,
                      [&](const auto& pair)
                      {
                          const auto* children = &content.children;
                          for (const auto& part : pair.second)
                          {
                              const auto found = std::ranges::find(*children, part, &scene::Node::name);
                              if (found == children->end())
                                  return true;
                              children = &found->children;
                          }
                          return false;
                      });
        root                  = replacement;
        state.editingRoot     = root;
        const Entity selected = tree.restore(world, root, bookmark);
        revealed              = INVALID_ENTITY;
        refreshSeconds        = 0;
        select(state, selected == INVALID_ENTITY ? root : selected, "Updated " + content.name);
    }

    void WorldEditorSession::discardDocument(const EcsControllerContext& ctx, EngineToolStateComponent& state)
    {
        if (sceneAnchor != INVALID_ENTITY)
        {
            auto restored          = std::make_shared<CompositionDocument>();
            restored->definitionId = restored->openedId = draft->openedId;
            restored->path                              = draft->path;
            restored->revision                          = sourceRevision(restored->path);
            restored->content = *scene::CompositionLibrary(projectResources()).load(restored->path);
            mount(ctx, state, std::move(restored), true);
        }
        else
        {
            leaveWorld(ctx.world);
            if (ctx.world.hasComponent<TransformComponent>(root))
                ctx.world.destroyEntity(root);
            auto markers      = std::move(markerCatalog);
            *this             = WorldEditorSession{};
            markerCatalog     = std::move(markers);
            state.editingRoot = state.selectedEntity = INVALID_ENTITY;
            state.selection.clear();
            state.selectionSource = EngineToolSelectionSource::None;
        }
    }
    void WorldEditorSession::restoreLayout(const EcsControllerContext& ctx, EngineToolStateComponent& state)
    {
        auto& world = ctx.world;
        if (root == INVALID_ENTITY ||
            (sceneAnchor != INVALID_ENTITY && transform::findAttachment(world, sceneAnchor, draft->openedId) != root))
            return;
        try
        {
            if (sceneAnchor != INVALID_ENTITY)
                CompositionDocument::validate(draft->content, *markerCatalog);
            NodePath path;
            findNode(world, state.selectedEntity, &path);
            replaceDocument(ctx, state, draft->content, path);
        }
        catch (const std::exception& error)
        {
            state.status = "Could not restore layout: " + std::string(error.what());
        }
    }

    void WorldEditorSession::execute(const EcsControllerContext& ctx,
                                     const ToolCommand&          command,
                                     EngineToolStateComponent&   state)
    {
        auto& world = ctx.world;
        try
        {
            gridEditor.cancel();
            if (editCatalog)
                inspector.waterEditor.cancel(world, *editCatalog);
            switch (command.type)
            {
            case ToolCommandType::SelectEntity:
            {
                const Entity entity{command.uintValue};
                if (world.hasComponent<TransformComponent>(entity) && entitySelectable(world, entity) &&
                    !isToolInternalEntity(world, entity))
                {
                    if (!command.boolValue && !command.index)
                    {
                        select(state, entity, entityDisplayName(world, entity));
                        break;
                    }
                    if (!findNode(world, entity))
                        throw std::runtime_error("Select authored objects in one document");
                    auto selection = state.selection;
                    if (selection.empty() && findNode(world, state.selectedEntity))
                        selection.push_back(state.selectedEntity);
                    const auto contains = [&](Entity ancestor, Entity child)
                    {
                        for (auto current = child; current != INVALID_ENTITY; current = parentOf(world, current))
                            if (current == ancestor)
                                return true;
                        return false;
                    };
                    if (command.boolValue && std::ranges::find(selection, entity) != selection.end())
                        std::erase(selection, entity);
                    else
                    {
                        const auto range =
                            command.index ? tree.range(state.selectedEntity, entity) : std::vector<Entity>{entity};
                        if (command.index)
                            selection.clear();
                        for (auto item : range)
                        {
                            if (!findNode(world, item))
                                continue;
                            if (std::ranges::any_of(selection,
                                                    [&](Entity parent)
                                                    {
                                                        return contains(parent, item);
                                                    }))
                                continue;
                            std::erase_if(selection,
                                          [&](Entity child)
                                          {
                                              return contains(item, child);
                                          });
                            selection.push_back(item);
                        }
                    }
                    state.selection       = std::move(selection);
                    state.selectedEntity  = state.selection.empty() ? INVALID_ENTITY : state.selection.back();
                    state.status          = std::to_string(state.selection.size()) + " selected";
                    state.selectionSource = EngineToolSelectionSource::Hierarchy;
                }
                break;
            }
            case ToolCommandType::ToggleObject:
            {
                const Entity folder{command.uintValue};
                tree.toggle(folder);
                if (folder == INVALID_ENTITY && isGeneratedObject(world, state.selectedEntity))
                {
                    state.selectedEntity  = INVALID_ENTITY;
                    state.selectionSource = EngineToolSelectionSource::None;
                }
                for (auto parent = parentOf(world, state.selectedEntity); parent != INVALID_ENTITY;
                     parent      = parentOf(world, parent))
                    if (parent == folder)
                    {
                        select(state, folder, entityDisplayName(world, folder));
                        break;
                    }
                refreshSeconds = 0;
                break;
            }
            case ToolCommandType::FilterHierarchy:
                tree.filter(command.value);
                refreshSeconds = 0;
                break;
            case ToolCommandType::HierarchyPage:
                tree.page = command.index;
                break;
            case ToolCommandType::SetGizmoMode:
                world.getSingleton<EngineGizmoStateComponent>().mode = static_cast<EngineGizmoMode>(command.index);
                break;
            case ToolCommandType::ToggleSnap:
            {
                auto& gizmo       = world.getSingleton<EngineGizmoStateComponent>();
                gizmo.snapEnabled = !gizmo.snapEnabled;
                state.status      = gizmo.snapEnabled ? "Snap  |  0.25 units, 15 degrees, 0.1 scale" : "Snapping off";
                break;
            }
            case ToolCommandType::Undo:
            case ToolCommandType::Redo:
            {
                const bool  redo = command.type == ToolCommandType::Redo;
                const auto* edit = draft->history.pending(redo);
                if (!edit)
                    break;
                if (edit->liveTarget && (*edit->liveTarget >= liveTargets.size() ||
                                         !world.hasComponent<TransformComponent>(liveTargets[*edit->liveTarget])))
                {
                    draft->history.discard(redo);
                    state.status = "Skipped an object that no longer exists";
                    break;
                }
                apply(ctx, *edit, redo, state);
                draft->history.advance(redo);
                state.status = std::string(redo ? "Redo  |  " : "Undo  |  ") + state.status;
                break;
            }
            case ToolCommandType::NameAttachment:
                attachmentName = command.value;
                break;
            case ToolCommandType::EditViewport:
            {
                if (command.value.starts_with("grid."))
                {
                    gridEditor.command(command);
                    if (gridEditor.painting())
                    {
                        inspector.waterEditor.tool = WaterEditor::Tool::Off;
                        placing                    = INVALID_ENTITY;
                        brush.tool                 = scene::TerrainTool::Off;
                    }
                }
                else if (command.value == "slice.frame" || command.value == "plane.frame")
                {
                    CameraFit fit;
                    if (const auto* plane = planes.active())
                    {
                        fit.centre   = planes.point({});
                        fit.halfAxes = {glm::vec3(planes.frame[0]) * plane->halfExtent.x,
                                        glm::vec3(0),
                                        glm::vec3(planes.frame[2]) * plane->halfExtent.y};
                    }
                    else
                    {
                        const auto matrix = transform::resolvedWorldMatrix(world, root);
                        const auto box    = draft->content.visualBounds(catalog()).transformed(matrix);
                        fit.centre        = (box.min + box.max) * .5f;
                        fit.halfAxes      = glm::mat3(glm::scale(glm::mat4(1), (box.max - box.min) * .5f));
                    }
                    if (command.value == "slice.frame")
                    {
                        if (slice.lower && slice.upper)
                        {
                            fit.centre.y    = .5f * (slice.top + slice.bottom);
                            fit.halfAxes[1] = {0, .5f * (slice.top - slice.bottom), 0};
                        }
                        else if (slice.lower || slice.upper)
                            fit.centre.y = slice.lower ? slice.bottom : slice.top;
                    }
                    const float aspect = rendering::controllerContext(ctx).sceneViewport.aspect();
                    if (world.getSingleton<EngineToolWorkspaceComponent>().isolated)
                        fit.frameOrbit(draft->camera, aspect);
                    else if (world.hasAny<EngineToolCameraStateComponent>())
                    {
                        const auto entity = world.getSingleton<EngineToolCameraStateComponent>().toolCameraEntity;
                        if (!world.hasComponent<CameraDescriptionComponent>(entity))
                            break;
                        auto&      camera = world.getComponent<CameraDescriptionComponent>(entity);
                        const auto forward =
                            glm::normalize(camera.target - world.getComponent<TransformComponent>(entity).position);
                        const auto distance = fit.distance(forward, camera.up, camera.fov, aspect, camera.nearClip);
                        transform::setLocalPosition(world, entity, fit.centre - forward * distance);
                        camera.target  = fit.centre;
                        camera.farClip = std::max(camera.farClip, 2 * distance);
                    }
                }
                else if (command.value.starts_with("slice."))
                    slice.command(command);
                else
                    planes.execute(command);
                break;
            }
            case ToolCommandType::EditMarker:
                editMarker(ctx, state, command);
                break;
            case ToolCommandType::Unpack:
            case ToolCommandType::SaveSelection:
                saveSelection(ctx, state, command);
                break;
            case ToolCommandType::AttachEffect:
            case ToolCommandType::AddNode:
            {
                scene::Node node;
                if (command.type == ToolCommandType::AttachEffect)
                {
                    editCatalog.reset();
                    auto request = draft->effectTargets.extract(command.value);
                    if (request.empty())
                        throw std::runtime_error("Effect saved. Attachment target removed");
                    Entity target = root;
                    for (const auto& part : request.mapped())
                        target = transform::findAttachment(world, target, part);
                    if (target == INVALID_ENTITY)
                        throw std::runtime_error("Effect saved. Attachment target moved");
                    state.selectedEntity = target;
                    node.name            = command.target.name;
                    node.source          = scene::Effect{command.value};
                }
                else
                    node = inspector.createAttachment(command.uintValue);
                if (const auto* link = std::get_if<scene::PrefabReference>(&node.source);
                    link && (link->id == draft->content.id || link->definition->references(draft->content.id)))
                    throw std::runtime_error("Cannot nest a prefab inside itself");
                const auto      target = state.selectedEntity;
                CompositionEdit edit;
                const auto*     owner = findNode(world, target, &edit.path);
                if (std::holds_alternative<scene::Terrain>(node.source) || target == INVALID_ENTITY || target == root ||
                    gridType(owner))
                {
                    place(ctx,
                          state,
                          std::move(node),
                          nullptr,
                          root == INVALID_ENTITY
                              ? std::nullopt
                              : std::optional<glm::vec3>(glm::vec3(transform::resolvedWorldMatrix(world, root)[3])));
                    break;
                }
                if (!owner)
                    throw std::runtime_error("Select an editable parent or the document root");
                if (std::holds_alternative<scene::PrefabReference>(owner->source))
                {
                    const auto  parent   = parentOf(world, target);
                    const auto& siblings = parent == root ? draft->content.children : findNode(world, parent)->children;
                    edit.siblingIndex    = owner - siblings.data();
                    if (node.name == owner->name)
                        node.name += " 2";
                    node.local.position = owner->local.position;
                    edit.change         = GroupEdit{uniqueName(world, parent, owner->name + " group"), std::move(node)};
                }
                else
                {
                    node.name = uniqueName(world, target, node.name);
                    edit.path.push_back(node.name);
                    edit.siblingIndex = owner->children.size();
                    edit.change       = SubtreeEdit{std::move(node), true};
                }
                apply(ctx, edit, true, state);
                record(std::move(edit));
                break;
            }
            case ToolCommandType::SetColliderSource:
            case ToolCommandType::EditCollider:
            {
                CompositionEdit edit;
                const Entity    entity = state.selectedEntity;
                const auto*     node   = findNode(world, entity, &edit.path);
                if (!node)
                    break;

                const auto&  highlight = debugdraw::ensureSettings(world).colliderHighlight;
                const auto   selection = highlight.entity == entity ? highlight.shape : 0;
                ColliderEdit change{node->colliders, std::nullopt, selection, selection};
                const bool   visual = std::holds_alternative<scene::Visual>(node->source);
                const auto*  active = world.hasComponent<ColliderComponent>(entity)
                                          ? &world.getComponent<ColliderComponent>(entity)
                                          : nullptr;
                if (command.type == ToolCommandType::SetColliderSource)
                {
                    if (!visual)
                        break;
                    const auto source = std::get<ColliderSource>(command.collider);
                    if (source == ColliderSource::Disabled)
                        change.after.emplace();
                    else if (source == ColliderSource::Override)
                    {
                        if (!active)
                            throw std::invalid_argument("Add a shape to create an override");
                        change.after = active->shapes;
                    }
                    else if (source != ColliderSource::Inherit)
                        throw std::invalid_argument("Unknown collider source");
                    if (source != ColliderSource::Override)
                        change.selection = 0;
                }
                else
                {
                    // Start with the effective shapes so editing an inherited part preserves its siblings.
                    auto& shapes = change.after.emplace();
                    if (active)
                        shapes = active->shapes;
                    std::optional<assets::AssetManifestBounds> bounds;
                    if (visual)
                    {
                        const auto& local = world.getComponent<BoundsComponent>(entity);
                        bounds.emplace(local.min, local.max);
                    }
                    change.selection =
                        ColliderInspector::edit(shapes, selection, command.collider, bounds ? &*bounds : nullptr);
                    if (!visual && shapes.empty())
                        change.after.reset();
                }
                if (change.before == change.after)
                    break;
                edit.change = std::move(change);
                apply(ctx, edit, true, state);
                record(std::move(edit));
                break;
            }
            case ToolCommandType::SetLocalTransform:
            {
                CompositionEdit edit;
                const auto*     node = findNode(world, state.selectedEntity, &edit.path);
                if (!node && (root == INVALID_ENTITY || state.selectedEntity != root))
                    break;
                const auto& before = node ? node->local : draft->content.placement;
                auto        local  = before;
                const auto  axis   = command.index % 3;
                if (command.index < 3)
                    local.position[axis] = command.floatValue;
                else if (command.index < 6)
                    local.rotation[axis] = glm::radians(command.floatValue);
                else
                {
                    if (command.floatValue == 0)
                        throw std::runtime_error("Scale cannot be zero");
                    local.scale[axis] = command.floatValue;
                }
                if (node && node->marker && command.index < 3)
                    snapMarker(world, state.selectedEntity, *node->marker, local);
                edit.change = TransformEdit{before, local};
                apply(ctx, edit, true, state);
                record(std::move(edit));
                break;
            }
            case ToolCommandType::RenameDocument:
            {
                if (root == INVALID_ENTITY || root.id != command.uintValue || command.value == draft->content.name)
                    break;
                requireNodeName(command.value);
                CompositionEdit edit;
                edit.change = NameEdit{draft->content.name, command.value};
                apply(ctx, edit, true, state);
                record(std::move(edit));
                break;
            }
            case ToolCommandType::RenameNode:
            case ToolCommandType::ReparentNode:
            case ToolCommandType::GroupNode:
            case ToolCommandType::DuplicateNode:
            case ToolCommandType::EditSource:
            case ToolCommandType::RemoveNode:
            {
                const bool inspectorEdit =
                    command.type == ToolCommandType::EditSource || command.type == ToolCommandType::ReparentNode;
                const Entity target =
                    command.type == ToolCommandType::ReparentNode && command.boolValue
                        ? Entity{static_cast<uint32_t>(command.index)}
                    : inspectorEdit || (command.type == ToolCommandType::RemoveNode && command.boolValue)
                        ? state.selectedEntity
                        : Entity{command.uintValue};
                CompositionEdit edit;
                const auto*     selected = findNode(world, target, &edit.path);
                if (!selected)
                    throw std::runtime_error("Generated objects and linked internals are read-only");
                if (gridType(selected))
                    throw std::runtime_error("Use the grid brush to edit this selection");
                const Entity parent   = parentOf(world, target);
                const auto&  node     = *selected;
                const auto&  siblings = parent == root ? draft->content.children : findNode(world, parent)->children;
                edit.siblingIndex     = static_cast<std::size_t>(&node - siblings.data());
                if (command.type == ToolCommandType::RemoveNode)
                {
                    if (draft->content.marker && !std::holds_alternative<scene::Water>(node.source))
                    {
                        DocumentEdit removal{draft->content, draft->content, edit.path, {}};
                        auto*        branch = &removal.after.children;
                        for (size_t i = 0; i + 1 < edit.path.size(); ++i)
                            branch = &std::ranges::find(*branch, edit.path[i], &scene::Node::name)->children;
                        branch->erase(branch->begin() + edit.siblingIndex);
                        auto&      marker    = *removal.after.marker;
                        const auto remaining = removal.after.markers(glm::mat4(1));
                        for (const auto& type : markerCatalog->types)
                        {
                            if (type.id != marker.type)
                                continue;
                            for (const auto& field : type.fields)
                            {
                                if (field.referenceType.empty())
                                    continue;
                                auto&      value   = marker.values.at(field.key);
                                const auto matches = [&](const auto& entry)
                                {
                                    return entry.node.marker->type == field.referenceType;
                                };
                                if (std::ranges::any_of(remaining,
                                                        [&](const auto& entry)
                                                        {
                                                            return matches(entry) && entry.node.marker->id == value;
                                                        }))
                                    continue;
                                const auto replacement = std::ranges::find_if(remaining, matches);
                                value = replacement == remaining.end() ? "" : replacement->node.marker->id;
                            }
                        }
                        edit.change = std::move(removal);
                    }
                    else
                        edit.change = SubtreeEdit{node, false};
                }
                else if (command.type == ToolCommandType::GroupNode)
                {
                    requireNodeName(command.value);
                    edit.change = GroupEdit{uniqueName(world, parent, command.value), std::nullopt};
                }
                else if (command.type == ToolCommandType::DuplicateNode)
                {
                    auto copy = node;
                    draft->content.renewMarkerIds(copy);
                    copy.name         = uniqueName(world, parent, node.name);
                    edit.siblingIndex = siblings.size();
                    edit.change       = SubtreeEdit{std::move(copy), true};
                }
                else if (command.type == ToolCommandType::RenameNode)
                {
                    if (command.value == node.name)
                        break;
                    requireNodeName(command.value);
                    auto destination   = edit.path;
                    destination.back() = command.value;
                    edit.change        = RelocationEdit{std::move(destination), {node.local, node.local}};
                }
                else if (command.type == ToolCommandType::ReparentNode)
                {
                    const Entity newParent{command.uintValue};
                    if (parent == newParent)
                        break;
                    NodePath destination;
                    if (newParent != root)
                    {
                        const auto* parentNode = findNode(world, newParent, &destination);
                        if (!parentNode || gridType(parentNode) ||
                            std::holds_alternative<scene::PrefabReference>(parentNode->source))
                            throw std::runtime_error("Choose a parent in the current document");
                    }
                    if (std::ranges::equal(edit.path, destination | std::views::take(edit.path.size())))
                        throw std::runtime_error("Cannot move an object into its own branch");
                    if (transform::findAttachment(world, newParent, node.name) != INVALID_ENTITY)
                        throw std::runtime_error("A sibling already uses this name");
                    destination.push_back(node.name);
                    const auto matrix = glm::inverse(transform::resolvedWorldMatrix(world, newParent)) *
                                        transform::resolvedWorldMatrix(world, target);
                    const auto local  = localPose(matrix);
                    edit.change       = RelocationEdit{std::move(destination), {node.local, local}};
                }
                else if (command.value == "editor.hide")
                {
                    rendering::setVisualVisible(world, state.selectedEntity, !command.boolValue);
                    if (command.boolValue)
                        hidden.push_back(state.selectedEntity);
                    else
                        std::erase(hidden, state.selectedEntity);
                    placing      = INVALID_ENTITY;
                    state.status = command.boolValue ? "Hidden until leaving World" : "Visible";
                    break;
                }
                else if (command.value == "editor.slopes")
                {
                    showSlopes = command.boolValue;
                    state.status =
                        showSlopes ? "Orange marks slopes above the default walker limit" : "Slope guide off";
                    break;
                }
                else if (command.value == "surface.align")
                {
                    alignSlope = command.boolValue;
                    break;
                }
                else if (command.value == "surface.drop" || command.value == "surface.place")
                {
                    drop         = command.value == "surface.drop";
                    placing      = drop || command.boolValue ? state.selectedEntity : INVALID_ENTITY;
                    state.status = placing == INVALID_ENTITY
                                       ? "Placement off"
                                       : "Click the surface to place  |  Toggle Place off to cancel";
                    break;
                }
                else if (std::holds_alternative<scene::Water>(node.source) && inspector.waterEditor.configure(command))
                {
                    if (inspector.waterEditor.tool != WaterEditor::Tool::Off)
                    {
                        gridEditor = {};
                        brush.tool = scene::TerrainTool::Off;
                        placing    = INVALID_ENTITY;
                    }
                    break;
                }
                else if (command.value.starts_with("brush."))
                {
                    if (command.value == "brush.tool")
                        brush.tool = static_cast<scene::TerrainTool>(command.uintValue);
                    else if (command.value.starts_with("brush.color") && command.index < 3)
                        brush.color[command.index] = command.floatValue;
                    else if (command.value == "brush.radius")
                        brush.radius = command.floatValue;
                    else if (command.value == "brush.strength")
                        brush.strength = command.floatValue;
                    else if (command.value == "brush.falloff")
                        brush.falloff = command.floatValue;
                    else if (command.value == "brush.level")
                        brush.level = command.floatValue;
                    else if (command.value == "brush.border")
                        brush.border = command.floatValue;
                    state.status = brush.tool == scene::TerrainTool::Off
                                       ? "Select and transform"
                                       : "Drag on terrain to sculpt  |  Brush Off to select";
                    break;
                }
                else if (command.value == "attach")
                {
                    auto child = inspector.createAttachment(command.uintValue);
                    child.name =
                        attachmentName.empty() ? uniqueName(world, state.selectedEntity, child.name) : attachmentName;
                    if (world.hasComponent<BoundsComponent>(state.selectedEntity))
                    {
                        const auto& bounds     = world.getComponent<BoundsComponent>(state.selectedEntity);
                        child.local.position   = (bounds.min + bounds.max) * 0.5f;
                        child.local.position.y = bounds.max.y;
                    }
                    edit.path.push_back(child.name);
                    edit.siblingIndex = node.children.size();
                    edit.change       = SubtreeEdit{std::move(child), true};
                }
                else
                {
                    auto updated = node.source;
                    inspector.editSource(updated, command);
                    edit.change = SourceEdit{node.source, std::move(updated)};
                }
                apply(ctx, edit, true, state);
                if (command.type == ToolCommandType::EditSource && command.value == "attach")
                    attachmentName.clear();
                record(std::move(edit));
                break;
            }
            case ToolCommandType::SaveDocument:
                if (!world.hasComponent<TransformComponent>(root))
                    throw std::runtime_error("No document to save");
                // The host depends on these top-level branches retaining their names and hierarchy.
                // Stable markers now carry those bindings, so the host validates roles and poses instead.
                draft->save(*markerCatalog);
                state.status = "Saved " + draft->path.filename().string();
                if (draft->content.marker)
                    state.status += "  |  Reload Scene to rebuild gameplay";
                break;
            case ToolCommandType::LoadDocument:
            {
                const auto&               name = command.value;
                scene::CompositionLibrary library(projectResources());
                const auto                path = library.catalog().resolve({assets::AssetKind::Prefab, name}).path;
                const Entity              nextAnchor = prefabAnchor(world, name);
                // A search result can be a child of a closed placement. Resolve its name path
                // against the replacement before changing the current document.
                NodePath targetPath;
                {
                    const Entity placement = transform::findAttachment(world, nextAnchor, name);
                    if (nextAnchor == INVALID_ENTITY || placement == INVALID_ENTITY)
                        throw std::runtime_error("Scene placement unloaded");
                    for (Entity item{command.uintValue}; item != placement; item = parentOf(world, item))
                    {
                        if (!world.hasComponent<HierarchyComponent>(item))
                            throw std::runtime_error("Scene object unloaded");
                        targetPath.push_back(world.getComponent<HierarchyComponent>(item).ownedAttachmentName);
                    }
                }
                Entity                        target = INVALID_ENTITY;
                scene::Composition            loaded;
                std::optional<SourceRevision> revision;
                Entity                        replacement = INVALID_ENTITY;
                {
                    revision = sourceRevision(path);
                    loaded   = *library.load(path);
                    CompositionDocument::validate(loaded, *markerCatalog);
                    if (!revision || revision != sourceRevision(path))
                        throw std::runtime_error("Source changed during load. Load it again.");
                    replacement = spawnDocument(ctx, loaded, nextAnchor, library.catalog());
                    target      = replacement;
                    for (const auto& part : std::views::reverse(targetPath))
                    {
                        target = transform::findAttachment(world, target, part);
                        if (target == INVALID_ENTITY)
                        {
                            world.destroyEntity(replacement);
                            throw std::runtime_error("Missing object in " + name + ": " + part);
                        }
                    }
                }

                // A scene placement outlives this editing session. Restore discarded edits
                // before leaving it, keeping the open group intact if either file fails.
                if (sceneAnchor != INVALID_ENTITY && sceneAnchor != nextAnchor && draft->history.dirty())
                {
                    try
                    {
                        const auto saved = library.prefab(draft->openedId);
                        replaceChild(world,
                                     sceneAnchor,
                                     draft->openedId,
                                     spawnDocument(ctx, *saved, sceneAnchor, library.catalog()));
                    }
                    catch (...)
                    {
                        if (replacement != INVALID_ENTITY)
                            world.destroyEntity(replacement);
                        throw;
                    }
                }
                if (nextAnchor != INVALID_ENTITY)
                    replaceChild(world, nextAnchor, name, replacement);
                if (root != INVALID_ENTITY && sceneAnchor == INVALID_ENTITY)
                    world.destroyEntity(root);

                resetViewportForDocument(name);
                draft = std::make_shared<CompositionDocument>();
                liveTargets.clear();
                renameAfterLoad     = command.boolValue;
                draft->path         = path;
                draft->definitionId = draft->openedId = name;
                select(state, target, "Loaded " + path.filename().string());
                tree.openDocument(replacement, true);
                sceneAnchor = nextAnchor;
                revealed    = INVALID_ENTITY;
                attachmentName.clear();
                root = replacement;
                editCatalog.reset();
                draft->content  = std::move(loaded);
                draft->revision = revision;
                refreshSeconds  = 0;
                break;
            }
            default:
                break;
            }
        }
        catch (const std::exception& error)
        {
            state.status = error.what();
        }
    }

    const scene::Node* WorldEditorSession::updateHierarchy(const EcsControllerContext& ctx, Entity selection)
    {
        auto&       world            = ctx.world;
        const auto* selected         = findNode(world, selection);
        const bool  changedSelection = selection != revealed;
        revealed                     = selection;
        if (changedSelection)
        {
            if (editCatalog)
                inspector.waterEditor.cancel(world, *editCatalog);
            inspector.waterEditor = {};
            if (const auto* type = gridType(selected))
            {
                // Replacing a draft after a stroke changes entity IDs, but keeps the active plane.
                if (gridFocus != selected->marker->id)
                {
                    planes.selected = type->gridPlane(*selected->marker);
                    gridFocus       = selected->marker->id;
                }
            }
            else if (!gridFocus.empty())
            {
                procedural.dirty = true;
                gridFocus.clear();
                gridEditor = {};
            }
        }
        if (selected && gridFocus.empty() && (changedSelection || parentChoices.empty()))
        {
            parentChoices          = {{root.id, "Root"}};
            const auto listParents = [&](const auto& self, Entity owner, const std::string& prefix) -> void
            {
                if (!world.hasComponent<HierarchyComponent>(owner))
                    return;
                for (const Entity child : world.getComponent<HierarchyComponent>(owner).children)
                {
                    if (child == selection || isLinkedPrefab(world, child) ||
                        (owner == root && gridType(findNode(world, child))) ||
                        !world.hasComponent<scene::CompositionNodeComponent>(child))
                        continue;
                    const auto label = prefix + world.getComponent<HierarchyComponent>(child).ownedAttachmentName;
                    parentChoices.push_back({child.id, label});
                    self(self, child, label + " / ");
                }
            };
            listParents(listParents, root, "");
        }

        refreshSeconds -= ctx.time ? ctx.time->unscaledDeltaTime : 0.0f;
        if (refreshSeconds <= 0 || changedSelection || tree.hasExpiredRows(world))
        {
            tree.refresh(world, root, selection, changedSelection);
            refreshSeconds = 0.5f;
        }
        return selected;
    }

    void WorldEditorSession::updateView(const EcsControllerContext& ctx,
                                        EngineToolStateComponent&   state,
                                        ToolShellView&              view)
    {
        auto& world = ctx.world;
        if (view.project && view.project->catalog)
            editCatalog = view.project->catalog;
        inspector.refreshChoices(view.project);
        if (const Entity picked = std::exchange(state.extendPick, INVALID_ENTITY); picked != INVALID_ENTITY)
        {
            ToolCommand command(ToolCommandType::SelectEntity);
            command.uintValue = picked.id;
            command.boolValue = !view.range;
            command.index     = view.range ? 1 : 0;
            execute(ctx, command, state);
        }
        const Entity picked = std::exchange(state.pickedPlacementChild, INVALID_ENTITY);
        if (picked != INVALID_ENTITY)
        {
            const auto anchor = parentOf(world, parentOf(world, picked));
            if (world.hasComponent<ToolPrefabAnchorComponent>(anchor))
            {
                ToolCommand load(ToolCommandType::LoadDocument);
                load.value     = world.getComponent<ToolPrefabAnchorComponent>(anchor).name;
                load.uintValue = picked.id;
                if (draft->history.dirty())
                    view.confirmLoad = std::move(load);
                else
                    execute(ctx, load, state);
            }
        }

        if (std::exchange(renameAfterLoad, false))
        {
            auto& rename     = view.renameDocument.emplace(ToolCommandType::RenameDocument);
            rename.uintValue = root.id;
            rename.value     = draft->content.name;
        }
        const auto* selected = updateHierarchy(ctx, state.selectedEntity);
        state.gridSelection  = gridFocus.empty() ? INVALID_ENTITY : state.selectedEntity;
        draft->selectedRoots.clear();
        for (auto entity : state.selection)
        {
            NodePath path;
            if (findNode(world, entity, &path))
                draft->selectedRoots.push_back(std::move(path));
        }
        draft->selection.clear();
        if (selected)
            findNode(world, state.selectedEntity, &draft->selection);
        if (world.hasAny<EngineGizmoStateComponent>())
        {
            const auto& gizmo = world.getSingleton<EngineGizmoStateComponent>();
            view.gizmoMode    = gizmo.mode;
            view.gizmos       = gizmo.enabled;
            view.snap         = gizmo.snapEnabled;
        }
        view.canExtract    = selected != nullptr && gridFocus.empty();
        view.canUndo       = draft->history.pending(false) != nullptr;
        view.canRedo       = draft->history.pending(true) != nullptr;
        view.canInspect    = world.hasComponent<TransformComponent>(revealed);
        view.documentDirty = draft->dirty();

        const auto targets = proxyTargets(world);
        view.documentName  = draft->definitionId.empty() ? "" : draft->content.name;
        view.hasDocument   = root != INVALID_ENTITY;
        inspector.additions(view.additions);

        tree.fillView(world, revealed, targets, view);
        for (auto& row : view.objects)
        {
            if (std::ranges::find(state.selection, row.entity) != state.selection.end())
                row.selected = true;
            if (row.entity != INVALID_ENTITY && (row.entity == root || (row.depth == 0 && !row.prefab.empty())))
            {
                row.documentRoot = true;
                row.nodeName     = entityDisplayName(world, row.entity);
            }
            else if (const auto* node = findNode(world, row.entity))
            {
                if (gridType(node))
                    row.kind = row.depth == 1 ? ObjectKind::Grid : ObjectKind::GridElement;
                else
                    row.nodeName = node->name;
            }
        }
        if (root != INVALID_ENTITY)
            planes.describe(world, view);
        if (root != INVALID_ENTITY)
            gridEditor.describe(view);
        if (root != INVALID_ENTITY)
            slice.describe(view);
        describeMarkers(ctx, view, selected);
        if (!gridFocus.empty() && state.selection.size() <= 1)
            return;
        if (state.selection.size() > 1)
        {
            view.propertySections.clear();
            auto& summary = view.propertySections.emplace_back();
            summary.title = std::to_string(state.selection.size()) + " selected objects";
            for (const auto entity : state.selection)
                summary.properties.push_back(readOnlyProperty("selected." + std::to_string(entity.id),
                                                              entity == state.selectedEntity ? "Active" : "Object",
                                                              entityDisplayName(world, entity)));
            return;
        }
        if (view.canInspect)
        {
            const auto describeRuntime = [&](ToolPropertySection& info)
            {
                const auto count = world.hasComponent<HierarchyComponent>(revealed)
                                       ? world.getComponent<HierarchyComponent>(revealed).children.size()
                                       : 0;
                info.properties.push_back(readOnlyProperty("children", "Children", std::to_string(count)));
                info.properties.push_back(readOnlyProperty("entity", "Entity ID", std::to_string(revealed.id)));
            };
            if (!selected)
            {
                const auto parentEntity = parentOf(world, revealed);
                const bool anchored     = world.hasComponent<ToolPrefabAnchorComponent>(parentEntity);
                const auto link         = linkedPrefabParent(world, revealed);
                view.colliderSource     = ColliderSource::ReadOnly;
                auto& info              = view.propertySections.emplace_back();
                info.title              = entityDisplayName(world, revealed);
                info.labelWidth         = 0.30f;
                if (revealed == root || anchored)
                {
                    const auto& source =
                        anchored ? world.getComponent<ToolPrefabAnchorComponent>(parentEntity).name : draft->openedId;
                    info.properties.push_back(readOnlyProperty(
                        "source",
                        "Prefab",
                        source.empty()     ? "Unsaved"
                        : revealed == root ? draft->content.name
                                           : catalog().resolve({assets::AssetKind::Prefab, source}).displayName));
                }
                else if (link != INVALID_ENTITY)
                    info.properties.push_back(readOnlyProperty("link", "Linked to", entityDisplayName(world, link)));
                else if (isGeneratedObject(world, revealed))
                    info.properties.push_back(readOnlyProperty("source", "Source", "Autogenerated"));
                if (revealed != root && !anchored)
                    info.properties.push_back(readOnlyProperty("category", "Type", entityCategory(world, revealed)));
                describeRuntime(info);
                NodeInspector::describeTransform(
                    world.getComponent<TransformComponent>(revealed), view.propertySections, revealed == root);
                return;
            }
            if (std::holds_alternative<scene::Water>(selected->source) ||
                std::holds_alternative<scene::Terrain>(selected->source))
                view.colliderSource = ColliderSource::ReadOnly;
            else if (std::holds_alternative<scene::Visual>(selected->source))
            {
                if (!selected->colliders)
                    view.colliderSource = ColliderSource::Inherit;
                else
                    view.colliderSource =
                        selected->colliders->empty() ? ColliderSource::Disabled : ColliderSource::Override;
            }
            view.canAttach      = (std::holds_alternative<scene::Visual>(selected->source) ||
                                   std::holds_alternative<std::monostate>(selected->source));
            view.attachmentName = attachmentName;
            auto& hierarchy     = view.propertySections.emplace_back();
            hierarchy.title     = draft->content.name;
            for (const auto& item : draft->selection)
                hierarchy.title += " / " + item;
            hierarchy.properties.push_back(readOnlyProperty("scope", "Save edits", draft->content.name));
            hierarchy.labelWidth = 0.30f;
            {
                auto& parent        = hierarchy.properties.emplace_back();
                parent.id           = "parent";
                parent.displayName  = "Parent";
                parent.kind         = ToolPropertyKind::Enum;
                parent.command.type = ToolCommandType::ReparentNode;
                parent.uintValue    = parentOf(world, revealed).id;
                parent.enumValues   = parentChoices;
            }
            if (std::holds_alternative<scene::Visual>(selected->source) ||
                std::holds_alternative<std::monostate>(selected->source))
            {
                auto& place =
                    hierarchy.properties.emplace_back(boolProperty("surface.place", "Place", placing == revealed));
                place.command.type = ToolCommandType::EditSource;
                auto& align = hierarchy.properties.emplace_back(boolProperty("surface.align", "Align", alignSlope));
                align.command.type  = ToolCommandType::EditSource;
                auto& ground        = hierarchy.properties.emplace_back();
                ground.id           = "surface.drop";
                ground.displayName  = "Ground";
                ground.kind         = ToolPropertyKind::Action;
                ground.textValue    = "Drop";
                ground.command.type = ToolCommandType::EditSource;
            }
            if (std::holds_alternative<scene::Visual>(selected->source) ||
                std::holds_alternative<scene::Terrain>(selected->source))
            {
                auto& hide        = hierarchy.properties.emplace_back(boolProperty(
                    "editor.hide", "Hide", world.hasComponent<rendering::HiddenVisualComponent>(revealed)));
                hide.command.type = ToolCommandType::EditSource;
            }
            if (std::holds_alternative<scene::Terrain>(selected->source))
            {
                auto& slopes = hierarchy.properties.emplace_back(boolProperty("editor.slopes", "Slopes", showSlopes));
                slopes.command.type = ToolCommandType::EditSource;
            }
            inspector.describe(*selected, view.canAttach, brush, view.propertySections, view.collisionNode);
            auto& info = view.propertySections.emplace_back();
            info.title = "Runtime";
            describeRuntime(info);
            return;
        }
    }
} // namespace gts::tools
