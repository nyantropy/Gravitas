#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

#include "ParticleEffectAsset.h"

struct ParticleEffectRegistryEntry
{
    ParticleEffectAsset             asset;
    std::filesystem::file_time_type lastWriteTime{};
    uint64_t                        version = 1;
    bool                            loaded  = false;
    bool                            checked = false;
};

struct ParticleEffectRegistryComponent
{
    std::unordered_map<std::string, ParticleEffectRegistryEntry> effects;
};
