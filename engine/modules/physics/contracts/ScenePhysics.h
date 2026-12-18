#pragma once

class GtsScene;
class IGtsPhysicsModule;

namespace gts::physics
{
    // Borrowed access until scene reset/destruction; lookup never installs physics.
    IGtsPhysicsModule* findScenePhysics(GtsScene& scene);

    const IGtsPhysicsModule* findScenePhysics(const GtsScene& scene);

    IGtsPhysicsModule& requireScenePhysics(GtsScene& scene);

    const IGtsPhysicsModule& requireScenePhysics(const GtsScene& scene);
} // namespace gts::physics
