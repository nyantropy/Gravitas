#include "ParticleEffectRegistry.h"

#include <iostream>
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

void ParticleEffectRegistryComponent::beginRefresh()
{
    for (auto& [path, entry] : effects)
        entry.checked = false;
}

const ParticleEffectRegistryEntry& ParticleEffectRegistryComponent::requireEffect(const std::string& path)
{
    const auto& entry = resolve(path);
    if (!entry.loaded)
        throw std::runtime_error("Cannot load particle effect: " + path + " - " + entry.error);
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
    if (error)
    {
        entry.error = error.message();
        return entry;
    }
    if ((entry.loaded || !entry.error.empty()) && entry.lastWriteTime == lastWrite)
        return entry;

    entry.lastWriteTime = lastWrite;
    ParticleEffectAsset loaded;
    if (gts::particles::loadParticleEffectAsset(path, loaded, &entry.error))
    {
        entry.asset  = std::move(loaded);
        entry.loaded = true;
        ++entry.version;
    }
    else
        std::cerr << "Cannot load particle effect " << path << " - " << entry.error << '\n';
    return entry;
}
