#include "EngineToolSelectionHighlightSystem.h"

#include <algorithm>

#include "BoundsComponent.h"
#include "HierarchyComponent.h"
#include "ColliderComponent.h"
#include "DebugDrawPrimitives.h"
#include "DebugDrawSettingsComponent.h"
#include "ECSWorld.h"
#include "HiddenVisualComponent.h"
#include "EcsControllerContext.h"
#include "EngineToolSelectionHelpers.h"
#include "EngineToolStateComponent.h"
#include "GlmConfig.h"
#include "WorldTransformComponent.h"

namespace gts::tools
{
    void EngineToolSelectionHighlightSystem::update(const EcsControllerContext& ctx)
    {
        auto& world = ctx.world;
        if (!world.hasAny<EngineToolStateComponent>())
            return;

        const auto& state = world.getSingleton<EngineToolStateComponent>();
        if (!state.visible)
            return;
        // A selected document gets one enclosing outline. Drawing one box per descendant
        // overwhelms both the viewport and the debug geometry budget for large prefabs.
        BoundsComponent extent{};
        const bool      enclose = state.editingRoot != INVALID_ENTITY && state.selectedEntity == state.editingRoot &&
                                  state.selection.size() <= 1;
        bool            found   = false;
        const auto      outline = [&](const auto& self, Entity entity) -> void
        {
            if (world.hasComponent<HierarchyComponent>(entity) && !world.hasComponent<BoundsComponent>(entity))
                for (auto child : world.getComponent<HierarchyComponent>(entity).children)
                    self(self, child);
            if (world.hasComponent<rendering::HiddenVisualComponent>(entity) || !isValidToolEntity(entity) ||
                isToolInternalEntity(world, entity) || !world.hasComponent<WorldTransformComponent>(entity) ||
                !world.hasComponent<BoundsComponent>(entity))
                return;

            const auto& settings = debugdraw::ensureSettings(world);
            // A second yellow outline would obscure the highlighted shape.
            if (settings.enabled && world.hasComponent<ColliderComponent>(entity))
            {
                const auto filter = settings.colliderFilter(world, entity);
                if (std::ranges::any_of(world.getComponent<ColliderComponent>(entity).shapes,
                                        [&](const auto& shape)
                                        {
                                            return filter.shows(shape);
                                        }))
                    return;
            }

            // Selection remains visible when optional debug guides are hidden.
            auto bounds = world.getComponent<BoundsComponent>(entity);
            if (enclose)
            {
                const auto& pose   = world.getComponent<WorldTransformComponent>(entity).matrix;
                const auto  centre = glm::vec3(pose * glm::vec4(.5f * (bounds.min + bounds.max), 1));
                const auto  half   = .5f * (bounds.max - bounds.min);
                const auto  span   = glm::abs(glm::vec3(pose[0])) * half.x + glm::abs(glm::vec3(pose[1])) * half.y +
                                     glm::abs(glm::vec3(pose[2])) * half.z;
                extent.min         = found ? glm::min(extent.min, centre - span) : centre - span;
                extent.max         = found ? glm::max(extent.max, centre + span) : centre + span;
                found              = true;
                return;
            }
            const auto  size = glm::abs(bounds.max - bounds.min);
            const float pad  = std::clamp(std::max({size.x, size.y, size.z, 1.0f}) * 0.005f, 0.004f, 0.020f);
            bounds.min -= glm::vec3(pad);
            bounds.max += glm::vec3(pad);
            const float thickness = settings.enabled ? settings.lineThickness * 1.35f : pad * 2.0f;
            debugdraw::bounds(world,
                              world.getComponent<WorldTransformComponent>(entity).matrix,
                              bounds,
                              debugdraw::DebugDrawColor::Yellow,
                              thickness);
        };
        if (state.selection.empty())
            outline(outline, state.selectedEntity);
        else
            for (auto entity : state.selection)
                outline(outline, entity);
        if (found)
            debugdraw::bounds(world, glm::mat4(1), extent, debugdraw::DebugDrawColor::Yellow, .025f);
    }
} // namespace gts::tools
