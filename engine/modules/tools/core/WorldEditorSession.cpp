#include "WorldEditorSession.h"

#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <utility>

#include "ActiveCameraViewStateComponent.h"
#include "BoundsComponent.h"
#include "AssetBrowserSession.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EngineGizmoStateComponent.h"
#include "EngineToolRaycast.h"
#include "EngineToolSelectionHelpers.h"
#include "EngineToolStateComponent.h"
#include "GtsPaths.h"
#include "HierarchyComponent.h"
#include "ToolCommand.h"
#include "TimeContext.h"
#include "ToolPane.h"
#include "ToolStringUtils.h"
#include "ToolEntityLabelComponent.h"
#include "ToolPrefabAnchorComponent.h"
#include "TransformDirtyHelpers.h"
#include "TransformHierarchyHelpers.h"
#include "TransformMatrixHelpers.h"
#include "VisualTint.h"

namespace gts::tools
{
    namespace
    {
        std::filesystem::path assetsRoot()
        {
            const auto directory = GtsPaths::getProjectRoot() / "resources/assets";
            return std::filesystem::is_directory(directory) ? directory : "resources/assets";
        }

        Entity parentOf(const ECSWorld& world, Entity entity)
        {
            return world.hasComponent<HierarchyComponent>(entity)
                       ? world.getComponent<HierarchyComponent>(entity).parent
                       : INVALID_ENTITY;
        }

        void labelPart(ECSWorld& world, Entity entity, const rendering::VisualPrefabPart& part)
        {
            world.addComponent(entity, ToolEntityLabelComponent{part.name, "Prefab"});
            for (const auto& attachment : part.attachments)
                world.addComponent(transform::findAttachment(world, entity, attachment.name),
                                   ToolEntityLabelComponent{attachment.name, "Prefab"});
        }

        Entity prefabAnchor(ECSWorld& world, const std::string& name)
        {
            Entity      result = INVALID_ENTITY;
            std::size_t count  = 0;
            world.forEach<ToolPrefabAnchorComponent, TransformComponent>(
                [&](Entity entity, const ToolPrefabAnchorComponent& link, const TransformComponent&)
                {
                    if (name.empty() || link.name == name)
                    {
                        ++count;
                        result = entity;
                    }
                });
            if (count > 1 && !name.empty())
                throw std::runtime_error("Multiple scene anchors for " + name);
            return count == 1 ? result : INVALID_ENTITY;
        }

        Entity
        spawnPrefab(const EcsControllerContext& ctx, const rendering::VisualPrefab& prefab, const std::string& name)
        {
            auto&        world = ctx.world;
            const Entity root  = prefab.instantiate(ctx, assetsRoot());
            world.addComponent(root, ToolEntityLabelComponent{name, "Prefab"});
            for (const auto& part : prefab.parts)
                labelPart(world, transform::findAttachment(world, root, part.name), part);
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
            state.selectedEntity  = entity;
            state.selectionSource = EngineToolSelectionSource::Hierarchy;
            state.status          = std::move(message);
        }
    } // namespace

    WorldEditorSession::Selection WorldEditorSession::selection(const ECSWorld& world, Entity entity)
    {
        if (root == INVALID_ENTITY || entity == INVALID_ENTITY || entity == root)
            return {};
        const Entity parent = parentOf(world, entity);
        if (parent == INVALID_ENTITY || (parent != root && parentOf(world, parent) != root))
            return {};
        const auto& link = world.getComponent<HierarchyComponent>(parent == root ? entity : parent);
        auto part = std::ranges::find(prefab.parts, link.ownedAttachmentName, &rendering::VisualPrefabPart::name);
        if (part == prefab.parts.end())
            return {};
        if (parent == root)
            return {&*part};
        const auto& child = world.getComponent<HierarchyComponent>(entity);
        auto        attachment =
            std::ranges::find(part->attachments, child.ownedAttachmentName, &rendering::VisualPrefabAttachment::name);
        if (attachment == part->attachments.end())
            return {};
        return {&*part, &*attachment};
    }

    void WorldEditorSession::capturePart(const ECSWorld& world, rendering::VisualPrefabPart& part) const
    {
        const Entity entity = transform::findAttachment(world, root, part.name);
        if (!world.hasComponent<TransformComponent>(entity))
            throw std::runtime_error("Missing prefab part: " + part.name);
        part.local = world.getComponent<TransformComponent>(entity);
        for (auto& child : part.attachments)
        {
            const Entity attached = transform::findAttachment(world, entity, child.name);
            if (!world.hasComponent<TransformComponent>(attached))
                throw std::runtime_error("Missing attachment: " + child.name);
            child.local = world.getComponent<TransformComponent>(attached);
        }
    }

    void WorldEditorSession::record(Edit edit)
    {
        pendingDiscard.clear();
        // Live scene edits share the undo stack but do not change the prefab's save point.
        edit.previousRevision = revision;
        if (edit.target == root || !edit.part.name.empty())
            revision = nextRevision++;
        edit.revision = revision;
        history.resize(cursor);
        if (history.size() == 128)
            history.erase(history.begin());
        history.push_back(std::move(edit));
        cursor         = history.size();
        refreshSeconds = 0;
    }

    void WorldEditorSession::syncScene(ECSWorld& world, EngineToolStateComponent& state)
    {
        if (sceneAnchor != INVALID_ENTITY && transform::findAttachment(world, sceneAnchor, openedName) != root)
        {
            *this                 = WorldEditorSession{};
            state.selectedEntity  = INVALID_ENTITY;
            state.selectionSource = EngineToolSelectionSource::None;
            state.status          = "Scene placement unloaded";
        }
        if (!world.hasAny<EngineGizmoStateComponent>())
            return;
        auto&        gizmo  = world.getSingleton<EngineGizmoStateComponent>();
        const Entity entity = std::exchange(gizmo.completedEntity, INVALID_ENTITY);
        if (entity == INVALID_ENTITY || !world.hasComponent<TransformComponent>(entity))
            return;
        Edit edit;
        edit.target = entity;
        edit.before = gizmo.dragStart;
        edit.after  = world.getComponent<TransformComponent>(entity);
        if (edit.before.position == edit.after.position && edit.before.rotation == edit.after.rotation &&
            edit.before.scale == edit.after.scale)
            return;
        const auto selected = selection(world, entity);
        if (selected.part)
            edit.part.name = selected.part->name;
        if (selected.attachment)
            edit.attachment = selected.attachment->name;
        const bool authored = entity == root || !edit.part.name.empty();
        state.status        = entityDisplayName(world, entity) + (authored ? "  |  Prefab changed" : "  |  Live edit");
        record(std::move(edit));
    }

    void WorldEditorSession::apply(const EcsControllerContext& ctx,
                                   const Edit&                 edit,
                                   bool                        forward,
                                   EngineToolStateComponent&   state)
    {
        auto&        world  = ctx.world;
        const auto&  part   = edit.part;
        const Entity owner  = part.name.empty() ? edit.target : transform::findAttachment(world, root, part.name);
        const Entity entity =
            edit.attachment.empty() ? owner : transform::findAttachment(world, owner, edit.attachment);
        if (edit.operation == Operation::Transform)
        {
            if (!world.hasComponent<TransformComponent>(entity))
                throw std::runtime_error("The edited object no longer exists");
            auto&       target = world.getComponent<TransformComponent>(entity);
            const auto& pose   = forward ? edit.after : edit.before;
            target.position    = pose.position;
            target.rotation    = pose.rotation;
            target.scale       = pose.scale;
            transform::markDirty(world, entity);
            select(state, entity, entityDisplayName(world, entity));
        }
        else if (edit.operation == Operation::Update)
        {
            const auto& updated = forward ? edit.updated : edit.part;
            if (edit.part.manifest != edit.updated.manifest)
            {
                const auto asset = updated.prepare(ctx, assetsRoot());
                asset.preload(ctx);
                const Entity replacement = asset.instantiate(world, updated.local);
                for (const auto& attachment : updated.attachments)
                {
                    const Entity child = transform::findAttachment(world, owner, attachment.name);
                    transform::attachOwnedChild(world, child, replacement, attachment.name);
                }
                replaceChild(world, root, updated.name, replacement);
                world.addComponent(replacement, ToolEntityLabelComponent{updated.name, "Prefab"});
                select(state, replacement, "Replaced visual  |  " + updated.name);
            }
            else if (edit.attachment.empty())
            {
                if (edit.part.unlit != edit.updated.unlit)
                    updated.prepare(ctx, assetsRoot()).applyMaterial(world, owner);
                else
                    rendering::setVisualTint(world, owner, glm::vec4(updated.tint, 1));
                select(state, owner, "Material  |  " + updated.name);
            }
            else
            {
                const auto child =
                    std::ranges::find(updated.attachments, edit.attachment, &rendering::VisualPrefabAttachment::name);
                if (child == updated.attachments.end())
                {
                    world.destroyEntity(entity);
                    select(state, owner, "Removed " + edit.attachment);
                }
                else if (entity == INVALID_ENTITY)
                {
                    const Entity attached = child->instantiate(world, owner, assetsRoot());
                    world.addComponent(attached, ToolEntityLabelComponent{child->name, "Prefab"});
                    select(state, attached, "Attached " + child->name);
                }
                else
                {
                    child->applySource(world, entity, assetsRoot());
                    select(state, entity, "Updated " + child->name);
                }
            }
            prefab.parts[edit.partIndex] = updated;
        }
        else if ((edit.operation == Operation::Add) == forward)
        {
            const Entity added = part.instantiate(ctx, root, assetsRoot());
            labelPart(world, added, part);
            prefab.parts.insert(prefab.parts.begin() + edit.partIndex, part);
            select(state, added, "Added " + part.name);
        }
        else
        {
            world.destroyEntity(entity);
            prefab.parts.erase(prefab.parts.begin() + edit.partIndex);
            select(state, root, "Removed " + part.name);
        }
        refreshSeconds = 0;
        pendingDiscard.clear();
    }

    void WorldEditorSession::place(const EcsControllerContext& ctx,
                                   const AssetBrowserEntry&    asset,
                                   EngineToolStateComponent&   state)
    {
        hierarchy   = true;
        details     = false;
        auto& world = ctx.world;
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

        const bool first = root == INVALID_ENTITY;
        try
        {
            auto        position = ray->origin + ray->direction * 3.0f;
            const auto& bounds   = asset.manifest.bounds;
            auto        anchor   = (bounds.min + bounds.max) * 0.5f;
            // A ray starting inside a prop reports distance zero. Keep looking for the floor below it.
            const auto surface = pickToolEntity(world, {position, {0, -1, 0}}, 0.0001f);
            if (surface)
            {
                position.y -= surface->distance;
                anchor.y = asset.manifest.scale.y < 0 ? bounds.max.y : bounds.min.y;
            }
            if (first)
            {
                prefab.placement.position = position;
                root = world.createEntityWith(prefab.placement, ToolEntityLabelComponent{"Prefab", "Prefab"});
            }

            Edit edit;
            edit.operation = Operation::Add;
            edit.partIndex = prefab.parts.size();
            auto& part     = edit.part;
            part.name      = asset.displayName;
            for (int i = 2; transform::findAttachment(world, root, part.name) != INVALID_ENTITY; ++i)
                part.name = asset.displayName + " " + std::to_string(i);
            part.manifest = asset.resourcePath;
            part.local.position =
                glm::vec3(glm::inverse(transform::resolvedWorldMatrix(world, root)) * glm::vec4(position, 1));
            part.local.scale = asset.manifest.scale;
            part.local.position -= anchor * part.local.scale;
            apply(ctx, edit, true, state);
            record(std::move(edit));
            search.clear();
            page = 0;
        }
        catch (const std::exception& error)
        {
            if (first && root != INVALID_ENTITY)
                world.destroyEntity(std::exchange(root, INVALID_ENTITY));
            state.status = error.what();
        }
    }

    bool WorldEditorSession::confirmDiscard(const std::string& action, std::string& status)
    {
        if (revision == savedRevision || pendingDiscard == action)
        {
            pendingDiscard.clear();
            return true;
        }
        pendingDiscard = action;
        status         = "Unsaved prefab. Repeat to discard or save first.";
        return false;
    }

    void WorldEditorSession::execute(const EcsControllerContext& ctx,
                                     const ToolCommand&          command,
                                     EngineToolStateComponent&   state)
    {
        auto& world = ctx.world;
        try
        {
            switch (command.type)
            {
            case ToolCommandType::ShowHierarchy:
                if (!hierarchy && command.index != 0 && root == INVALID_ENTITY && fileName.empty())
                {
                    const Entity anchor = prefabAnchor(world, {});
                    if (anchor != INVALID_ENTITY)
                    {
                        fileName     = world.getComponent<ToolPrefabAnchorComponent>(anchor).name;
                        state.status = "Load " + fileName + " to edit the scene placement";
                    }
                }
                hierarchy = command.index != 0;
                details   = command.index == 2;
                if (details)
                    inspector.refreshChoices(assetsRoot());
                refreshSeconds = 0;
                revealed       = INVALID_ENTITY;
                break;
            case ToolCommandType::SelectEntity:
            {
                const Entity entity{command.uintValue};
                if (world.hasComponent<TransformComponent>(entity) && entitySelectable(world, entity) &&
                    !isToolInternalEntity(world, entity))
                    select(state, entity, entityDisplayName(world, entity));
                break;
            }
            case ToolCommandType::FilterHierarchy:
                search         = command.value;
                page           = 0;
                refreshSeconds = 0;
                break;
            case ToolCommandType::HierarchyPage:
                page = command.index;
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
                const bool redo = command.type == ToolCommandType::Redo;
                if (redo ? cursor == history.size() : cursor == 0)
                    break;
                const auto  index = redo ? cursor : cursor - 1;
                const auto& edit  = history[index];
                if (edit.operation == Operation::Transform && edit.part.name.empty() &&
                    !world.hasComponent<TransformComponent>(edit.target))
                {
                    history.erase(history.begin() + index);
                    if (!redo)
                        --cursor;
                    state.status = "Skipped an object that no longer exists";
                    break;
                }
                apply(ctx, edit, redo, state);
                revision     = redo ? edit.revision : edit.previousRevision;
                cursor       = redo ? cursor + 1 : cursor - 1;
                state.status = std::string(redo ? "Redo  |  " : "Undo  |  ") + state.status;
                break;
            }
            case ToolCommandType::NameAttachment:
                attachmentName = command.value;
                break;
            case ToolCommandType::EditPrefab:
            case ToolCommandType::RemovePart:
            {
                const auto selected = selection(world, state.selectedEntity);
                if (!selected.part)
                    break;
                Edit edit;
                edit.partIndex = static_cast<std::size_t>(selected.part - prefab.parts.data());
                edit.part      = *selected.part;
                capturePart(world, edit.part);
                const bool remove = command.type == ToolCommandType::RemovePart;
                if (remove && !selected.attachment)
                    edit.operation = Operation::Remove;
                else
                {
                    edit.operation = Operation::Update;
                    edit.updated   = edit.part;
                    auto& children = edit.updated.attachments;
                    if (selected.attachment)
                    {
                        edit.attachment = selected.attachment->name;
                        auto child =
                            std::ranges::find(children, edit.attachment, &rendering::VisualPrefabAttachment::name);
                        if (remove)
                            children.erase(child);
                        else
                            PrefabInspector::editAttachment(*child, command);
                    }
                    else if (command.value == "attach")
                    {
                        auto        child    = inspector.createAttachment(command.uintValue, attachmentName, edit.part);
                        const auto& bounds   = world.getComponent<BoundsComponent>(state.selectedEntity);
                        child.local.position = (bounds.min + bounds.max) * 0.5f;
                        child.local.position.y = bounds.max.y;
                        edit.attachment        = child.name;
                        children.push_back(std::move(child));
                    }
                    else
                        inspector.editPart(edit.updated, command);
                }
                apply(ctx, edit, true, state);
                if (command.value == "attach")
                    attachmentName.clear();
                record(std::move(edit));
                break;
            }
            case ToolCommandType::NamePrefab:
                fileName = command.value;
                pendingDiscard.clear();
                break;
            case ToolCommandType::NewPrefab:
            case ToolCommandType::SavePrefab:
            case ToolCommandType::LoadPrefab:
            {
                const bool     create  = command.type == ToolCommandType::NewPrefab;
                constexpr auto allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-";
                if (!create && (fileName.empty() || fileName.find_first_not_of(allowed) != std::string::npos))
                    throw std::runtime_error("Enter a prefab name using letters, numbers, - or _");
                const auto path = GtsPaths::getProjectRoot() / "resources/prefabs" / (fileName + ".json");
                if (command.type == ToolCommandType::SavePrefab)
                {
                    if (sceneAnchor != INVALID_ENTITY && openedName != fileName)
                        throw std::runtime_error("Save the scene placement as " + openedName);
                    if (openedName != fileName && std::filesystem::exists(path))
                        throw std::runtime_error("Name in use. Load it first or choose another name.");
                    if (!world.hasComponent<TransformComponent>(root))
                        throw std::runtime_error("No prefab to save");
                    prefab.placement = world.getComponent<TransformComponent>(root);
                    for (auto& part : prefab.parts)
                        capturePart(world, part);
                    std::filesystem::create_directories(path.parent_path());
                    prefab.save(path);
                    state.status = "Saved " + path.filename().string();
                }
                else
                {
                    if (!confirmDiscard(create ? "new" : "load:" + fileName, state.status))
                        break;
                    const Entity            nextAnchor = create ? INVALID_ENTITY : prefabAnchor(world, fileName);
                    rendering::VisualPrefab loaded;
                    Entity                  replacement = INVALID_ENTITY;
                    if (!create)
                    {
                        loaded      = rendering::VisualPrefab::load(path);
                        replacement = spawnPrefab(ctx, loaded, fileName);
                    }

                    // A scene placement outlives this editing session. Restore discarded edits
                    // before leaving it, keeping the open group intact if either file fails.
                    if (sceneAnchor != INVALID_ENTITY && sceneAnchor != nextAnchor && revision != savedRevision)
                    {
                        try
                        {
                            const auto saved =
                                rendering::VisualPrefab::load(path.parent_path() / (openedName + ".json"));
                            replaceChild(world, sceneAnchor, openedName, spawnPrefab(ctx, saved, openedName));
                        }
                        catch (...)
                        {
                            if (replacement != INVALID_ENTITY)
                                world.destroyEntity(replacement);
                            throw;
                        }
                    }
                    if (nextAnchor != INVALID_ENTITY)
                        replaceChild(world, nextAnchor, fileName, replacement);
                    if (root != INVALID_ENTITY && sceneAnchor == INVALID_ENTITY)
                        world.destroyEntity(root);

                    if (create)
                    {
                        fileName.clear();
                        state.selectedEntity  = INVALID_ENTITY;
                        state.selectionSource = EngineToolSelectionSource::None;
                        state.status          = "Choose an asset in Assets and click Add to World";
                    }
                    else
                        select(state, replacement, "Loaded " + path.filename().string());
                    sceneAnchor = nextAnchor;
                    attachmentName.clear();
                    root   = replacement;
                    prefab = std::move(loaded);
                    history.clear();
                    cursor         = 0;
                    page           = 0;
                    refreshSeconds = 0;
                    search.clear();
                }
                savedRevision = revision;
                pendingDiscard.clear();
                openedName = fileName;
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

    void WorldEditorSession::fillView(const EcsControllerContext&     ctx,
                                      const EngineToolStateComponent& state,
                                      ToolShellView&                  view)
    {
        auto& world = ctx.world;
        if (world.hasAny<EngineGizmoStateComponent>())
        {
            const auto& gizmo = world.getSingleton<EngineGizmoStateComponent>();
            view.gizmoMode    = gizmo.mode;
            view.gizmos       = gizmo.enabled;
            view.snap         = gizmo.snapEnabled;
        }
        view.canUndo     = cursor != 0;
        view.canRedo     = cursor != history.size();
        const auto selected = selection(world, state.selectedEntity);
        view.canRemove      = selected.part != nullptr;
        details             = details && view.canRemove;
        view.details        = details;
        view.hierarchy      = hierarchy;
        view.prefabDirty = revision != savedRevision;
        if (!hierarchy)
            return;

        view.hierarchySearch = search;
        view.prefabName      = fileName;
        view.hasPrefab       = root != INVALID_ENTITY;
        if (details)
        {
            view.canAttach        = !selected.attachment;
            view.attachmentName   = attachmentName;
            view.propertySections = inspector.describe(*selected.part, selected.attachment);
            revealed              = INVALID_ENTITY;
            return;
        }

        // Bound retained widget work even when a procedural scene contains thousands of tiles.
        constexpr std::size_t pageSize         = 32;
        const bool            changedSelection = state.selectedEntity != revealed;
        refreshSeconds -= ctx.time ? ctx.time->unscaledDeltaTime : 0.0f;
        if (refreshSeconds <= 0 || changedSelection)
        {
            objects.clear();
            const auto append = [&](const auto& self, Entity entity) -> void
            {
                const auto& label = world.getComponent<ToolEntityLabelComponent>(entity);
                if (entitySelectable(world, entity) && !isToolInternalEntity(world, entity) &&
                    (toolui::matchesSearch(label.name, search) || toolui::matchesSearch(label.category, search)))
                    objects.push_back(entity);
                if (world.hasComponent<HierarchyComponent>(entity))
                {
                    for (Entity child : world.getComponent<HierarchyComponent>(entity).children)
                        if (world.hasComponent<ToolEntityLabelComponent>(child) &&
                            world.hasComponent<TransformComponent>(child))
                            self(self, child);
                }
            };
            if (root != INVALID_ENTITY && world.hasComponent<ToolEntityLabelComponent>(root))
                append(append, root);
            world.forEach<ToolEntityLabelComponent, TransformComponent>(
                [&](Entity entity, const ToolEntityLabelComponent&, const TransformComponent&)
                {
                    if (entity == root)
                        return;
                    const Entity parent = parentOf(world, entity);
                    if (parent == INVALID_ENTITY || !world.hasComponent<ToolEntityLabelComponent>(parent))
                        append(append, entity);
                });
            refreshSeconds = 0.5f;
        }

        if (changedSelection)
        {
            revealed         = state.selectedEntity;
            const auto found = std::ranges::find(objects, revealed);
            if (found != objects.end())
                page = static_cast<std::size_t>(found - objects.begin()) / pageSize;
        }
        view.objectCount        = objects.size();
        view.pages              = std::max<std::size_t>(1, (objects.size() + pageSize - 1) / pageSize);
        page                    = std::min(page, view.pages - 1);
        view.page               = page;
        const std::size_t first = page * pageSize;
        for (std::size_t i = first; i < std::min(first + pageSize, objects.size()); ++i)
        {
            const Entity entity = objects[i];
            if (!world.hasComponent<TransformComponent>(entity))
            {
                refreshSeconds = 0;
                continue;
            }
            auto& row    = view.objects.emplace_back();
            row.entity   = entity;
            row.selected = entity == state.selectedEntity;
            row.primary  = entityDisplayName(world, entity);
            if (entity == root)
                row.primary = "Prefab  /  " + (openedName.empty() ? std::string("Untitled") : openedName);
            for (Entity parent = parentOf(world, entity); parent != INVALID_ENTITY; parent = parentOf(world, parent))
                ++row.depth;
            if (row.depth)
                row.primary = ">  " + row.primary;
            row.secondary = "#" + std::to_string(entity.id);
        }
    }
} // namespace gts::tools
