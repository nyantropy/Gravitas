#pragma once

class IGtsPhysicsModule;

namespace gts::physics
{
    namespace detail
    {
        // Installed alongside the scene-owned implementation. This binding only
        // borrows it; destruction never dereferences or deletes the implementation.
        struct ScenePhysicsBinding
        {
            IGtsPhysicsModule& physics;
        };
    } // namespace detail
} // namespace gts::physics
