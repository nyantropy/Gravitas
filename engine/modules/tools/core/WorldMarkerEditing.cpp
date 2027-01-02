#include "WorldEditorSession.h"
#include <algorithm>
#include <stdexcept>
#include <utility>
#include "BoundsComponent.h"
#include "DebugDrawPrimitives.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EngineToolSelectionHelpers.h"
#include "EngineToolStateComponent.h"
#include "ToolPane.h"
#include "ToolEntityLabelComponent.h"
#include "ToolInternalComponent.h"
#include "ToolPropertyTypes.h"
#include "TransformHierarchyHelpers.h"
#include "TransformMatrixHelpers.h"

namespace gts::tools
{
    namespace
    {
        bool accepts(const MarkerType& type, MarkerTarget target)
        {
            return std::ranges::find(type.targets, target) != type.targets.end();
        }

        std::vector<std::pair<std::string, std::string>> optionsFor(const MarkerField&        field,
                                                                    const scene::Composition& content)
        {
            std::vector<std::pair<std::string, std::string>> options;
            for (const auto& choice : field.choices)
                options.emplace_back(choice, choice);
            if (!field.referenceType.empty())
                for (const auto& entry : content.markers(glm::mat4(1)))
                    if (entry.node.marker->type == field.referenceType)
                        options.emplace_back(entry.node.marker->id, entry.node.name + " / " + entry.node.marker->id);
            return options;
        }

        void drawMarker(ECSWorld& world, const glm::mat4& matrix)
        {
            using debugdraw::DebugDrawColor;
            const auto tip = glm::vec3(matrix * glm::vec4(0, .15f, .85f, 1));
            debugdraw::bounds(world, matrix, {{-.15f, 0, -.15f}, {.15f, .3f, .15f}}, DebugDrawColor::Yellow, .017f);
            for (float x : {-.16f, 0.f, .16f})
                debugdraw::line(world,
                                glm::vec3(matrix * glm::vec4(x, .15f, x == 0 ? 0.f : .6f, 1)),
                                tip,
                                DebugDrawColor::Yellow,
                                .022f);
        }
    } // namespace

    void WorldEditorSession::snapMarker(const ECSWorld&      world,
                                        Entity               entity,
                                        const scene::Marker& marker,
                                        TransformComponent&  local) const
    {
        if (!markerCatalog->snap)
            return;
        const auto parent = glm::inverse(transform::resolvedWorldMatrix(world, root)) *
                            transform::resolvedWorldMatrix(world, parentOf(world, entity));
        if (const auto snapped =
                markerCatalog->snap(draft->content, marker, glm::vec3(parent * glm::vec4(local.position, 1))))
        {
            if (!transform::decomposeMatrixToTransform(glm::inverse(parent) * *snapped, local))
                throw std::runtime_error("Choose a parent without shear");
        }
    }

    void WorldEditorSession::editMarker(const EcsControllerContext& ctx,
                                        EngineToolStateComponent&   state,
                                        const ToolCommand&          command,
                                        std::optional<glm::vec3>    position)
    {
        if (root == INVALID_ENTITY)
            throw std::runtime_error("Open a prefab to edit markers");
        DocumentEdit edit;
        edit.before = edit.after = draft->content;
        auto& content            = edit.after;
        auto* current            = findNode(ctx.world, state.selectedEntity, &edit.previous);
        edit.selection           = edit.previous;
        scene::Node* node        = nullptr;
        auto*        branch      = &content.children;
        if (current)
            for (const auto& name : edit.selection)
            {
                node   = &*std::ranges::find(*branch, name, &scene::Node::name);
                branch = &node->children;
            }
        const auto& types = markerCatalog->types;
        if (command.value == "add" || command.value == "preview" || command.value == "marker.type")
        {
            const bool attach = command.value == "marker.type";
            if (attach && !current && state.selectedEntity != root)
                throw std::runtime_error("Choose an editable object");
            if (attach && !command.uintValue)
                (node ? node->marker : content.marker).reset();
            else
            {
                const auto type = attach ? types.begin() + command.uintValue - 1
                                         : std::ranges::find(types, command.target.id, &MarkerType::id);
                if (type == types.end())
                    throw std::runtime_error("Unknown marker");
                scene::Marker marker{content.nextMarkerId(type->id), type->id, {}};
                for (const auto& field : type->fields)
                {
                    auto& value        = marker.values[field.key];
                    value              = field.initial;
                    const auto choices = optionsFor(field, content);
                    if (value.empty() && !choices.empty())
                        value = choices.front().first;
                }
                if (!attach && accepts(*type, MarkerTarget::Definition))
                {
                    node = nullptr;
                    edit.selection.clear();
                }
                else if (!attach && accepts(*type, MarkerTarget::Group))
                {
                    node       = &content.children.emplace_back();
                    node->name = type->label;
                    for (int i = 2; transform::findAttachment(ctx.world, root, node->name) != INVALID_ENTITY; ++i)
                        node->name = type->label + " " + std::to_string(i);
                    edit.selection    = {node->name};
                    const auto matrix = transform::resolvedWorldMatrix(ctx.world, root);
                    if (position)
                        node->local.position = glm::vec3(glm::inverse(matrix) * glm::vec4(*position, 1));
                    if (markerCatalog->snap)
                        if (const auto result = markerCatalog->snap(content, marker, node->local.position))
                            if (!transform::decomposeMatrixToTransform(*result, node->local))
                                throw std::runtime_error("Cannot represent marker placement");
                    if (command.value == "preview")
                    {
                        drawMarker(ctx.world, matrix * node->local.getModelMatrix());
                        return;
                    }
                }
                if (!accepts(*type, CompositionDocument::target(node)))
                    throw std::runtime_error(type->label + ": select an appropriate authored object first");
                auto& slot = node ? node->marker : content.marker;
                if (slot && !attach)
                    throw std::runtime_error("Marker already assigned. Change it in the Inspector");
                if (command.value == "preview")
                    return;
                slot = std::move(marker);
                if (node && content.marker)
                    for (const auto& owner : types)
                        if (owner.id == content.marker->type)
                            for (const auto& field : owner.fields)
                                if (field.referenceType == type->id && content.marker->values.at(field.key).empty())
                                    content.marker->values[field.key] = slot->id;
            }
        }
        else
        {
            auto&      marker = (node ? node->marker : content.marker).value();
            const auto type   = std::ranges::find(types, marker.type, &MarkerType::id);
            if (type == types.end())
                throw std::runtime_error("Unknown marker type");
            const auto& field   = type->fields.at(command.index);
            const auto  options = optionsFor(field, content);
            marker.values.at(field.key) =
                options.empty() ? std::to_string(command.intValue) : options.at(command.uintValue - 1).first;
        }
        CompositionEdit action;
        action.change = std::move(edit);
        apply(ctx, action, true, state);
        record(std::move(action));
    }

    const MarkerType* WorldEditorSession::gridType(const scene::Node* node) const
    {
        if (!markerCatalog || !node || !node->marker)
            return nullptr;
        const auto& types = markerCatalog->types;
        const auto  type  = std::ranges::find(types, node->marker->type, &MarkerType::id);
        return type != types.end() && type->gridPlane ? &*type : nullptr;
    }

    void WorldEditorSession::describeMarkers(const EcsControllerContext& ctx,
                                             ToolShellView&              view,
                                             const scene::Node*          selected)
    {
        if (root == INVALID_ENTITY || !markerCatalog)
            return;
        const auto& types   = markerCatalog->types;
        const auto& content = draft->content;
        if (!view.additions.empty())
            for (uint32_t i = types.size(); i-- > 0;)
                if (!types[i].gridPlane)
                    view.additions.insert(view.additions.begin() + 1, {1000000 + i, types[i].label});
        auto&      world = ctx.world;
        const auto frame = transform::resolvedWorldMatrix(world, root);
        // Validation and guides depend on the draft. Placement and cuts can change every frame.
        if (!markerPreview || stroke)
        {
            auto& preview = markerPreview.emplace();
            try
            {
                CompositionDocument::validate(content, *markerCatalog);
            }
            catch (const std::exception& error)
            {
                preview.issue = error.what();
            }
            if (markerCatalog->guides)
            {
                try
                {
                    preview.guides = markerCatalog->guides(content);
                }
                catch (const std::exception& error)
                {
                    preview.guideIssue = error.what();
                }
            }
        }
        if (!markerPreview->issue.empty())
        {
            auto& diagnostic = view.propertySections.emplace_back();
            diagnostic.title = "Cannot publish";
            diagnostic.properties.push_back(readOnlyProperty("marker.issue", "Check", markerPreview->issue));
            world.getSingleton<EngineToolStateComponent>().status = markerPreview->issue;
        }
        if (!markerPreview->guideIssue.empty())
            world.getSingleton<EngineToolStateComponent>().status = markerPreview->guideIssue;
        const auto limits = slice.interval();
        for (const auto& guide : markerPreview->guides)
        {
            if (!gridFocus.empty())
                break;
            const auto  pose   = frame * guide.pose;
            const float radius = .5f * glm::dot(glm::abs(glm::vec3(pose[0].y, pose[1].y, pose[2].y)), guide.size);
            if (pose[3].y + radius < limits.x || pose[3].y - radius > limits.y)
                continue;
            debugdraw::bounds(world,
                              pose,
                              {-guide.size * .5f, guide.size * .5f},
                              guide.color.x > guide.color.y ? debugdraw::DebugDrawColor::Orange
                                                            : debugdraw::DebugDrawColor::Cyan,
                              .012f);
        }
        if (!gridFocus.empty())
            return;
        // Find authored markers once before attaching preview children. A separate tree
        // search per marker is expensive in large compositions with many editable cells.
        std::vector<std::pair<Entity, const scene::Node*>> markers;
        world.forEachNonstructural<const scene::CompositionNodeComponent>(
            [&](Entity entity, const scene::CompositionNodeComponent& instance)
            {
                if (instance.markerId.empty())
                    return;
                const auto* node = findNode(world, entity);
                if (node && node->marker && node->marker->id == instance.markerId)
                    markers.emplace_back(entity, node);
            });
        for (const auto& [entity, node] : markers)
        {
            if (gridType(node))
                continue;
            if (std::holds_alternative<std::monostate>(node->source) && !world.hasComponent<BoundsComponent>(entity))
                world.addComponent(entity, BoundsComponent{{-.2f, 0, -.2f}, {.2f, .4f, .2f}});
            const auto type = std::ranges::find(types, node->marker->type, &MarkerType::id);
            if (view.isolated && type != types.end() && !type->previewModel.empty())
            {
                const auto previewName = "@preview:" + node->marker->id;
                if (transform::findAttachment(world, entity, previewName) == INVALID_ENTITY)
                {
                    try
                    {
                        const auto&        model = catalog().model(type->previewModel);
                        TransformComponent pose;
                        pose.position = type->previewOffset;
                        pose.scale    = model.scale;
                        scene::Visual visual;
                        visual.modelId = type->previewModel;
                        const auto child =
                            visual.instantiate(ctx, pose, catalog(), std::vector<physics::ColliderShape>{}, entity);
                        world.addComponent(child, ToolInternalComponent{});
                        world.addComponent(child, ToolEntityLabelComponent{type->label, "Tools", false});
                        transform::attachOwnedChild(world, child, entity, previewName);
                        auto& bounds = world.getComponent<BoundsComponent>(entity);
                        bounds.min   = pose.position + pose.scale * model.bounds.min;
                        bounds.max   = pose.position + pose.scale * model.bounds.max;
                    }
                    catch (const std::exception& error)
                    {
                        world.getSingleton<EngineToolStateComponent>().status = error.what();
                    }
                }
            }
            const auto pose = transform::resolvedWorldMatrix(world, entity);
            if (pose[3].y >= limits.x && pose[3].y <= limits.y)
                drawMarker(world, pose);
        }
        if (!view.canInspect || (!selected && revealed != root) || types.empty())
            return;
        if (selected && !(std::holds_alternative<std::monostate>(selected->source) ||
                          std::holds_alternative<scene::Visual>(selected->source) ||
                          std::holds_alternative<scene::PrefabReference>(selected->source)))
            return;
        const auto& marker    = selected ? selected->marker : content.marker;
        auto&       section   = view.propertySections.emplace_back();
        section.title         = "Marker";
        auto& selector        = section.properties.emplace_back();
        selector.id           = "marker.type";
        selector.displayName  = selected ? "Role" : "Definition";
        selector.kind         = ToolPropertyKind::Enum;
        selector.command.type = ToolCommandType::EditMarker;
        selector.enumValues   = {{0, "None"}};
        for (uint32_t i = 0; i < types.size(); ++i)
        {
            if (types[i].gridPlane || !accepts(types[i], CompositionDocument::target(selected)))
                continue;
            selector.enumValues.push_back({i + 1, types[i].label});
            if (marker && types[i].id == marker->type)
                selector.uintValue = i + 1;
        }
        if (!marker || !selector.uintValue)
            return;
        const auto& fields = types[selector.uintValue - 1].fields;
        section.properties.push_back(readOnlyProperty("marker.id", "Local ID", marker->id));
        for (size_t i = 0; i < fields.size(); ++i)
        {
            const auto& field   = fields[i];
            const auto  found   = marker->values.find(field.key);
            const auto  value   = found == marker->values.end() ? field.initial : found->second;
            auto&       input   = section.properties.emplace_back();
            input.id            = "marker." + field.key;
            input.displayName   = field.label;
            input.command.type  = ToolCommandType::EditMarker;
            input.command.index = i;
            if (field.choices.empty() && field.referenceType.empty())
            {
                input.kind     = ToolPropertyKind::Int;
                input.minInt   = field.minimum;
                input.maxInt   = field.maximum;
                input.intValue = std::atoi(value.c_str());
                continue;
            }
            input.kind         = ToolPropertyKind::Enum;
            const auto choices = optionsFor(field, content);
            for (uint32_t index = 0; index < choices.size(); ++index)
            {
                input.enumValues.push_back({index + 1, choices[index].second});
                if (value == choices[index].first)
                    input.uintValue = index + 1;
            }
            if (!input.uintValue)
                input.enumValues.insert(input.enumValues.begin(), {0, "Choose..."});
        }
    }
} // namespace gts::tools
