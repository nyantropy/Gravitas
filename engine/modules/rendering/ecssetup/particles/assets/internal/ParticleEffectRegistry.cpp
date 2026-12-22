#include "ParticleEffectRegistry.h"

#include <stdexcept>
#include <system_error>
#include <utility>
#include "ECSWorld.h"
#include "ParticleEffectAssetIO.h"

ParticleEffectRegistryComponent& ParticleEffectRegistryComponent::ensure(ECSWorld& world)
{
    return world.hasAny<ParticleEffectRegistryComponent>() ? world.getSingleton<ParticleEffectRegistryComponent>()
                                                           : world.createSingleton<ParticleEffectRegistryComponent>();
}

const ParticleEffectRegistryEntry& ParticleEffectRegistryComponent::requireEffect(const std::string& path)
{
    const auto& entry = resolve(path);
    if (!entry.loaded)
        throw std::runtime_error("Cannot load particle effect: " + path);
    return entry;
}

const ParticleEffectRegistryEntry& ParticleEffectRegistryComponent::resolve(const std::string& path)
{
    auto& entry = effects[path];
    if (entry.checked)
        return entry;

    entry.checked = true;
    std::error_code error;
    const auto      lastWrite = std::filesystem::last_write_time(path, error);
    if (error || (entry.loaded && entry.lastWriteTime == lastWrite))
        return entry;

    ParticleEffectAsset loaded;
    if (gts::particles::loadParticleEffectAsset(path, loaded))
    {
        entry.asset         = std::move(loaded);
        entry.lastWriteTime = lastWrite;
        entry.loaded        = true;
        ++entry.version;
    }
    return entry;
}
