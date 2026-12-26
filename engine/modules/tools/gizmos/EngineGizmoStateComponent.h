#pragma once

#include <cstdint>
#include <limits>

#include "Entity.h"
#include "TransformComponent.h"
#include "GlmConfig.h"

namespace gts::tools
{
    enum class EngineGizmoMode
    {
        Move,
        Rotate,
        Scale
    };

    enum class EngineGizmoSpace
    {
        World,
        Local
    };

    enum class EngineGizmoAxis
    {
        None,
        X,
        Y,
        Z
    };

    struct EngineGizmoStateComponent
    {
        EngineGizmoMode    mode = EngineGizmoMode::Move;
        TransformComponent dragStart;
        uint32_t dragShape       = 0; // Zero edits the entity. Retain the target until the completed drag is recorded.
        Entity   completedEntity = INVALID_ENTITY;
        bool             enabled      = true;
        EngineGizmoSpace space        = EngineGizmoSpace::World;
        bool             snapEnabled  = false;
        float            snapStep     = 0.25f;
        float            handleLength = 1.35f;

        EngineGizmoAxis hoveredAxis = EngineGizmoAxis::None;
        EngineGizmoAxis activeAxis  = EngineGizmoAxis::None;
        Entity          activeEntity{std::numeric_limits<EntityId>::max()};

        glm::vec3 dragAxisWorld{1.0f, 0.0f, 0.0f};
        glm::vec3 dragPlaneNormal{0.0f, 0.0f, 1.0f};
        glm::vec3 dragStartHit{0.0f};
        glm::vec3 dragStartPosition{0.0f};
    };
} // namespace gts::tools
