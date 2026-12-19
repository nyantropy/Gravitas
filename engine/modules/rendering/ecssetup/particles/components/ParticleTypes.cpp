#include "ParticleTypes.h"

void ParticleBudgetState::resetFrameStats()
{
    requestedSimulatedParticles = 0;
    activeParticles             = 0;
    spawnedParticles            = 0;
    renderedParticles           = 0;
    culledEmitters              = 0;
    budgetClippedEmitters       = 0;
    collisionEvents             = 0;
    deathEvents                 = 0;
    eventSpawnedParticles       = 0;
}
