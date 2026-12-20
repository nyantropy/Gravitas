#pragma once
#include "GlmConfig.h"
class ECSWorld;
struct BoundsComponent;
struct ActiveCameraViewStateComponent;
namespace gts::debugdraw
{
    enum class DebugDrawColor
    {
        White,
        Red,
        Green,
        Blue,
        Cyan,
        Yellow,
        Orange,
        Purple,
        Grey
    };
    void clear(ECSWorld& world);
    void line(ECSWorld& world, const glm::vec3& start, const glm::vec3& end, DebugDrawColor color, float thickness);
    void bounds(ECSWorld&              world,
                const glm::mat4&       model,
                const BoundsComponent& localBounds,
                DebugDrawColor         color,
                float                  thickness);
    void basis(ECSWorld& world, const glm::mat4& worldMatrix, float length, float thickness, bool localSpace);
    void ray(ECSWorld&        world,
             const glm::vec3& origin,
             const glm::vec3& direction,
             float            length,
             DebugDrawColor   color,
             float            thickness);
    void frustumFromViewProj(ECSWorld& world, const glm::mat4& viewProjMatrix, DebugDrawColor color, float thickness);
    void frustum(ECSWorld& world, const ActiveCameraViewStateComponent& camera, DebugDrawColor color, float thickness);
} // namespace gts::debugdraw
