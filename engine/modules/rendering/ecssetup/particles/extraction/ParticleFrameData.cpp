#include "ParticleFrameData.h"

#include "ECSWorld.h"
#include "ParticleFrameDataComponent.h"

const ParticleFrameData& gts::rendering::particleFrame(const ECSWorld& world)
{
    static const ParticleFrameData empty;
    return world.hasAny<ParticleFrameDataComponent>() ? world.getSingleton<ParticleFrameDataComponent>().frameData
                                                       : empty;
}

bool ParticleFrameData::empty() const
{
    return drawCommands.empty() && meshDrawCommands.empty();
}

void ParticleFrameData::clear()
{
    cameraViewID               = 0;
    emitterCount               = 0;
    visibleEmitterCount        = 0;
    culledEmitterCount         = 0;
    simulatedParticleCount     = 0;
    renderedParticleCount      = 0;
    budgetClippedParticleCount = 0;
    collisionEventCount        = 0;
    deathEventCount            = 0;
    eventSpawnedParticleCount  = 0;
    renderBudget               = 0;
    instances.clear();
    drawCommands.clear();
    meshInstances.clear();
    meshDrawCommands.clear();
}
