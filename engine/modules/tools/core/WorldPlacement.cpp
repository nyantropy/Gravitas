#include <algorithm>
#include "SliceRay.h"
#include "EngineToolCameraStateComponent.h"
#include "WorldEditorSession.h"
#include "NodeInspector.h"
#include "EngineToolWorkspaceComponent.h"
#include <exception>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <utility>
#include "ActiveCameraViewStateComponent.h"
#include "AssetBrowserSession.h"
#include "BoundsComponent.h"
#include "EngineToolSelectionHelpers.h"
#include "ToolEntityLabelComponent.h"
#include "ToolInternalComponent.h"
#include "ToolPrefabAnchorComponent.h"
#include "ToolCommand.h"
#include "TransformDirtyHelpers.h"
#include "VisualAsset.h"
#include "DebugDrawPrimitives.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolRaycast.h"
#include "EngineToolStateComponent.h"
#include "HierarchyComponent.h"
#include "TransformHierarchyHelpers.h"
#include "TransformMatrixHelpers.h"
#include <gtc/matrix_transform.hpp>
#include <gtx/quaternion.hpp>

namespace gts::tools
{
    void WorldEditorSession::placeAsset(const EcsControllerContext& ctx,
                                        EngineToolStateComponent&   state,
                                        const AssetDocument&        asset,
                                        std::optional<glm::vec3>    point)
    {
        if (!asset.canPlace())
            return;
        editCatalog = asset.catalog;
        scene::Node node;
        node.name = asset.displayName;
        if (asset.prefab)
        {
            node.source = scene::PrefabReference{asset.prefab->id, asset.prefab};
            place(ctx, state, std::move(node), &asset.prefabBounds, point);
            return;
        }
        auto& visual      = node.source.emplace<scene::Visual>();
        visual.modelId    = asset.manifest.id;
        visual.appearance = asset.selectedAppearance().name;
        node.local.scale  = asset.manifest.scale;
        place(ctx, state, std::move(node), &asset.manifest.bounds, point);
    }

    void WorldEditorSession::clearAssetPreview(ECSWorld& world)
    {
        if (assetPreview != INVALID_ENTITY)
            world.destroyEntity(std::exchange(assetPreview, INVALID_ENTITY));
    }

    void WorldEditorSession::updateViewportEditing(const EcsControllerContext& ctx,
                                                   EngineToolStateComponent&   state,
                                                   const AssetDrag&            drag)
    {
        updateGestures(ctx, state, drag);
        if (root == INVALID_ENTITY || !markerCatalog)
            return;
        const bool changed = std::exchange(gridEditor.proposalChanged, false);
        if (!changed && !procedural.dirty)
            return;
        const auto* proposed = gridEditor.proposal();
        procedural.dirty     = true;
        try
        {
            procedural.refresh(ctx.world,
                               root,
                               sceneAnchor,
                               markerCatalog->viewport,
                               proposed ? *proposed : draft->content,
                               proposed ? planes.selected : std::string{});
        }
        catch (const std::exception& e)
        {
            state.status = e.what();
        }
    }
    void WorldEditorSession::updateGestures(const EcsControllerContext& ctx,
                                            EngineToolStateComponent&   state,
                                            const AssetDrag&            drag)
    {
        auto& world = ctx.world;
        if (root != INVALID_ENTITY && markerCatalog)
        {
            try
            {
                planes.refresh(markerCatalog->viewport, draft->content, transform::resolvedWorldMatrix(world, root));
                gridEditor.bind(markerCatalog->viewport, draft->content, planes);
            }
            catch (const std::exception& e)
            {
                procedural.dirty |= gridEditor.proposal() != nullptr;
                gridDisplay.clear(world);
                gridEditor   = {};
                planes       = {};
                state.status = e.what();
            }
        }
        else
        {
            planes     = {};
            gridEditor = {};
        }
        const auto* asset = drag.asset;
        slice.update(planes);
        if (root == INVALID_ENTITY)
            slice = {};
        slice.publish(world);
        if (!asset && drag.markerType.empty() && drag.effectId.empty() && !drag.pointLight)
        {
            clearAssetPreview(world);
            auto& waterEditor = inspector.waterEditor;
            if (root != INVALID_ENTITY && state.selectedEntity != INVALID_ENTITY)
            {
                auto* node   = findNode(world, state.selectedEntity);
                auto* source = node ? std::get_if<scene::Water>(&node->source) : nullptr;
                if (source)
                {
                    try
                    {
                        auto next = waterEditor.gesture(world, state.selectedEntity, *source, catalog(), planes);
                        if (next)
                        {
                            CompositionEdit edit;
                            findNode(world, state.selectedEntity, &edit.path);
                            edit.change = SourceEdit{*source, *next};
                            *source     = std::move(*next);
                            record(std::move(edit));
                            state.status = "Updated " + node->name;
                        }
                    }
                    catch (const std::exception& e)
                    {
                        waterEditor.cancel(world, catalog());
                        state.status = e.what();
                    }
                    if (waterEditor.tool != WaterEditor::Tool::Off)
                        return;
                }
            }
            if (root != INVALID_ENTITY && markerCatalog && (!gridFocus.empty() || gridEditor.painting()))
            {
                try
                {
                    auto request = gridEditor.preview(world,
                                                      planes,
                                                      markerCatalog->viewport,
                                                      draft->content,
                                                      transform::resolvedWorldMatrix(world, root),
                                                      gridFocus,
                                                      gridDisplay);
                    if (!gridEditor.painting())
                    {
                        updatePlacement(ctx, state);
                        updateBrush(world, state);
                        return;
                    }
                    if (!request)
                        return;
                    const auto   message = gridEditor.message();
                    DocumentEdit change;
                    change.before        = draft->content;
                    change.after         = std::move(*request);
                    change.previous      = draft->selection;
                    change.previousRoots = draft->selectedRoots;
                    change.branch        = gridEditor.branch;
                    {
                        // A brush may split or remove the selected patch. Keep its nearest surviving parent.
                        const auto* children = &change.after.children;
                        for (const auto& part : change.previous)
                        {
                            const auto node = std::ranges::find(*children, part, &scene::Node::name);
                            if (node == children->end())
                                break;
                            change.selection.push_back(part);
                            children = &node->children;
                        }
                        CompositionEdit action;
                        action.change = std::move(change);
                        apply(ctx, action, true, state);
                        record(std::move(action));
                    }
                    state.status = message;
                }
                catch (const std::exception& e)
                {
                    gridEditor.invalidate();
                    gridDisplay.clear(world);
                    state.status = e.what();
                }
                return;
            }
            gridDisplay.clear(world);
            updatePlacement(ctx, state);
            updateBrush(world, state);
            return;
        }
        if (editCatalog)
            inspector.waterEditor.cancel(world, *editCatalog);
        gridEditor.invalidate();
        gridDisplay.clear(world);
        auto& capture         = world.getSingleton<EngineToolInputCaptureComponent>();
        capture.worldConsumed = true;
        const bool released   = capture.primaryReleased;
        if (!capture.pointerOverViewport || capture.pointerOverToolUi ||
            !world.hasAny<ActiveCameraViewStateComponent>())
        {
            clearAssetPreview(world);
            return;
        }

        const auto& camera = world.getSingleton<ActiveCameraViewStateComponent>();
        const auto  ray =
            camera.valid ? buildToolPickRay(camera, capture.viewportPointerX, capture.viewportPointerY) : std::nullopt;
        std::optional<EngineToolHit> hit;
        if (ray)
        {
            hit = planes.active() ? planes.hit(*ray) : pickToolEntity(world, *ray, root, assetPreview);
            if (!hit && !planes.active() && ray->direction.y < 0 && world.hasAny<EngineToolWorkspaceComponent>() &&
                world.getSingleton<EngineToolWorkspaceComponent>().isolated)
                hit = WorkingPlanes{}.hit(*ray);
        }
        if (!hit || !insideSlice(world, ray->origin.y + ray->direction.y * hit->distance))
        {
            clearAssetPreview(world);
            if (released)
                state.status = "No surface found";
            return;
        }

        const auto point = ray->origin + ray->direction * hit->distance;
        if (!drag.markerType.empty())
        {
            try
            {
                ToolCommand add(ToolCommandType::EditMarker);
                add.value     = released ? "add" : "preview";
                add.target.id = drag.markerType;
                editMarker(ctx, state, add, point);
            }
            catch (const std::exception& error)
            {
                state.status = error.what();
            }
            return;
        }
        if (released)
        {
            clearAssetPreview(world);
            // Dropping on a closed placement opens its definition only when no document is active.
            if (hit->selection != INVALID_ENTITY && root == INVALID_ENTITY && !draft->creating &&
                draft->definitionId.empty())
            {
                for (auto item = hit->selection; item != INVALID_ENTITY; item = parentOf(world, item))
                {
                    const auto anchor = parentOf(world, item);
                    if (!world.hasComponent<ToolPrefabAnchorComponent>(anchor))
                        continue;
                    ToolCommand load(ToolCommandType::LoadDocument);
                    load.value     = world.getComponent<ToolPrefabAnchorComponent>(anchor).name;
                    load.uintValue = item.id;
                    execute(ctx, load, state);
                    if (root == INVALID_ENTITY)
                        return;
                    break;
                }
            }
            if (asset)
                placeAsset(ctx, state, *asset, point);
            else if (drag.pointLight)
                place(ctx, state, inspector.createAttachment(NodeInspector::PointLightOption), nullptr, point);
            else
            {
                scene::Node node;
                node.name   = catalog().resolve({assets::AssetKind::Particle, drag.effectId}).displayName;
                node.source = scene::Effect{drag.effectId};
                place(ctx, state, std::move(node), nullptr, point);
            }
            return;
        }

        if (!asset)
        {
            debugdraw::basis(world, glm::translate(glm::mat4(1), point), .25f, .012f, true);
            return;
        }

        const auto& manifest      = asset->manifest;
        const auto& bounds        = asset->prefab ? asset->prefabBounds : manifest.bounds;
        auto        foot          = (bounds.min + bounds.max) * .5f;
        foot.y                    = manifest.scale.y < 0 ? bounds.max.y : bounds.min.y;
        const auto         parent = root == INVALID_ENTITY ? glm::mat4(1) : transform::resolvedWorldMatrix(world, root);
        TransformComponent pose;
        pose.scale  = manifest.scale;
        auto matrix = parent * pose.getModelMatrix();
        matrix[3]   = glm::vec4(point - glm::mat3(matrix) * foot, 1);
        debugdraw::bounds(world, matrix, {bounds.min, bounds.max}, debugdraw::DebugDrawColor::Cyan, .007f);
        if (!transform::decomposeMatrixToTransform(matrix, pose))
        {
            clearAssetPreview(world);
            return;
        }
        if (assetPreview != INVALID_ENTITY)
        {
            auto& target    = world.getComponent<TransformComponent>(assetPreview);
            target.position = pose.position;
            transform::markDirty(world, assetPreview);
            return;
        }

        try
        {
            if (asset->prefab)
            {
                // A drag is a visual guide. Only the drop creates colliders, emitters and lights.
                assetPreview    = world.createEntityWith(pose, ToolInternalComponent{});
                const auto show = [&](const auto& self, Entity parent, const std::vector<scene::Node>& nodes) -> void
                {
                    for (const auto& node : nodes)
                    {
                        const auto* visual = std::get_if<scene::Visual>(&node.source);
                        const auto* link   = std::get_if<scene::PrefabReference>(&node.source);
                        if (!visual && !link && node.children.empty())
                            continue;
                        const Entity part = visual
                                                ? visual->prepare(ctx, *asset->catalog).instantiate(world, node.local)
                                                : world.createEntityWith(node.local);
                        world.addComponent(part, ToolInternalComponent{});
                        transform::attachOwnedChild(world, part, parent, node.name);
                        self(self, part, link ? link->definition->children : node.children);
                    }
                };
                show(show, assetPreview, asset->prefab->children);
                return;
            }
            rendering::VisualAsset visual(
                ctx, manifest, {.55f, .9f, 1.f, 1.f}, false, asset->selectedAppearance().name);
            visual.preload(ctx);
            assetPreview = visual.instantiate(world, pose);
            world.addComponent(assetPreview, ToolInternalComponent{});
            world.addComponent(assetPreview, ToolEntityLabelComponent{"Placement preview", "Tools", false});
        }
        catch (const std::exception& error)
        {
            clearAssetPreview(world);
            state.status = error.what();
        }
    }

    void WorldEditorSession::updatePlacement(const EcsControllerContext& ctx, EngineToolStateComponent& state)
    {
        if (placing == INVALID_ENTITY)
            return;
        auto&           world    = ctx.world;
        const auto      entity   = placing;
        const bool      downward = std::exchange(drop, false);
        CompositionEdit edit;
        const auto*     node = findNode(world, entity, &edit.path);
        if (state.selectedEntity != entity || !node)
        {
            placing = INVALID_ENTITY;
            return;
        }
        auto& capture         = world.getSingleton<EngineToolInputCaptureComponent>();
        capture.worldConsumed = true;
        const auto parent =
            transform::resolvedWorldMatrix(world, world.getComponent<HierarchyComponent>(entity).parent);
        auto        pose = parent * node->local.getModelMatrix();
        glm::vec3   foot(0);
        const auto* bounds =
            world.hasComponent<BoundsComponent>(entity) ? &world.getComponent<BoundsComponent>(entity) : nullptr;
        if (bounds)
        {
            foot   = (bounds->min + bounds->max) * 0.5f;
            foot.y = pose[1].y < 0 ? bounds->max.y : bounds->min.y;
        }
        std::optional<EngineToolPickRay> ray;
        if (downward)
        {
            placing = INVALID_ENTITY;
            const glm::vec3 origin(pose * glm::vec4(foot, 1));
            ray = EngineToolPickRay{origin + glm::vec3(0, 0.75f, 0), {0, -1, 0}};
        }
        else if (capture.pointerOverViewport && !capture.pointerOverToolUi && !capture.toolUiPressed &&
                 world.hasAny<ActiveCameraViewStateComponent>())
        {
            const auto& camera = world.getSingleton<ActiveCameraViewStateComponent>();
            if (camera.valid)
                ray = buildToolPickRay(camera, capture.viewportPointerX, capture.viewportPointerY);
        }
        if (!ray)
            return;
        const auto surface =
            planes.active() && !downward ? planes.hit(*ray) : pickToolEntity(world, *ray, root, entity);
        if (!surface || !insideSlice(world, ray->origin.y + ray->direction.y * surface->distance))
        {
            if (downward || capture.primaryPressed)
                state.status = "No surface found";
            return;
        }
        const auto point  = ray->origin + ray->direction * surface->distance;
        const auto up     = glm::normalize(glm::vec3(pose[1]));
        const auto normal = alignSlope ? surface->normal : glm::vec3(0, 1, 0);
        pose              = glm::mat4_cast(glm::rotation(up.y < 0 ? -up : up, normal)) * pose;
        pose[3]           = glm::vec4(point - glm::mat3(pose) * foot, 1);
        if (!downward && !capture.primaryPressed)
        {
            if (bounds)
                debugdraw::bounds(world, pose, *bounds, debugdraw::DebugDrawColor::Cyan, 0.007f);
            debugdraw::line(world, point, point + normal * 0.25f, debugdraw::DebugDrawColor::Yellow, 0.012f);
            return;
        }
        try
        {
            TransformComponent local;
            if (!transform::decomposeMatrixToTransform(glm::inverse(parent) * pose, local))
                throw std::runtime_error("Placement would shear the object");
            edit.change = TransformEdit{node->local, local};
            apply(ctx, edit, true, state);
            record(std::move(edit));
            placing      = INVALID_ENTITY;
            state.status = "Placed on surface";
        }
        catch (const std::exception& error)
        {
            state.status = error.what();
        }
    }
} // namespace gts::tools
