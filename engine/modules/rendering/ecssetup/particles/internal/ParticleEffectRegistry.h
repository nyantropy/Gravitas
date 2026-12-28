#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

#include "ParticleEffectAsset.h"

class ECSWorld;

struct ParticleEffectRegistryEntry
{
    ParticleEffectAsset             asset;
    std::string                     error;
    std::filesystem::file_time_type lastWriteTime{};
    uint64_t                        version = 1;
    bool                            loaded  = false;
    bool                            checked = false;
};

struct ParticleEffectRegistryComponent
{
    static ParticleEffectRegistryComponent& ensure(ECSWorld& world);
    void                                    beginRefresh();
    const ParticleEffectRegistryEntry&      requireEffect(const std::string& path);
    const ParticleEffectRegistryEntry&      resolve(const std::string& path);

    std::unordered_map<std::string, ParticleEffectRegistryEntry> effects;
};
