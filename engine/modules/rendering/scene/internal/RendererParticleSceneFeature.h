#pragma once

#include <string>
#include <vector>

#include "Entity.h"
#include "RendererExecutionInputs.h"

class ECSWorld;
struct ParticleEffectAsset;

namespace gts::rendering
{
    void installRendererParticleSceneFeature(ECSWorld& world, const RendererExecutionInputs& execution);

    void appendParticleEffectPaths(const ECSWorld& world, std::vector<std::string>& paths);
    void bindParticlePreview(ECSWorld& world, Entity entity, const ParticleEffectAsset& asset);
    void setParticlePreviewPlayback(ECSWorld& world, Entity entity, bool playing, float timeScale);
}
