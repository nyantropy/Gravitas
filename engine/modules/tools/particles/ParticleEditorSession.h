#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include "ParticleEffectAsset.h"
#include "ParticleModuleAuthoring.h"

namespace gts::tools
{
    class ParticleEditorSession
    {
        public:
        bool               hasAsset() const;
        bool               isDirty() const;
        bool               isPlaying() const;
        float              timeScale() const;
        const std::string& path() const;

        const ParticleEffectAsset& asset() const;

        size_t selectedEmitterIndex() const;
        size_t selectedModuleIndex() const;

        bool open(const std::string& path, std::string& status, bool protectDirty, bool forceReload);

        static std::filesystem::path projectDirectory();
        static void collectFiles(const std::filesystem::path& rootPath, std::vector<std::string>& effectPaths);

        bool create(std::string name, bool copyCurrent, std::string& status);

        bool save(std::string& status);

        bool reload(std::string& status);

        void togglePlayback(std::string& status);

        void selectEmitter(size_t index);

        void selectModule(size_t index);

        bool addEmitter(const std::string& name, bool duplicate, std::string& status);

        void renameEmitter(const std::string& name, std::string& status);

        bool removeEmitter(std::string& status);

        bool setSelectedEmitterEnabled(bool enabled, std::string& status);

        bool setSelectedEmitterMaxParticles(uint32_t maxParticles, std::string& status);

        bool setSelectedEmitterEmissionRate(float emissionRate, std::string& status);

        bool setSelectedEmitterLifetimeMin(float lifetimeMin, std::string& status);

        bool setSelectedEmitterLifetimeMax(float lifetimeMax, std::string& status);

        bool setSelectedModuleEnabled(bool enabled, std::string& status);

        static std::pair<float, float>
        floatParameterBounds(const gts::particles::ParticleModuleInstance&            module,
                             const gts::particles::ParticleModuleParameterDefinition& field);

        bool setSelectedModuleParameter(const std::string&            parameterId,
                                        std::variant<float, uint32_t> value,
                                        std::string&                  status);

        ParticleEffectEmitter* selectedEmitter();

        const ParticleEffectEmitter* selectedEmitter() const;

        const gts::particles::ParticleModuleInstance* selectedModule() const;

        void clampSelection();

        std::string title() const;

        private:
        bool writeAsset(std::string path, ParticleEffectAsset saveAsset, std::string& status);

        static void recompileEmitter(ParticleEffectEmitter& emitter);

        static void syncSelectedEmitterModuleParameters(ParticleEffectEmitter& emitter);

        bool                loaded            = false;
        bool                dirty             = false;
        bool                playbackPaused    = false;
        float               playbackTimeScale = 1.0f;
        size_t              emitterIndex      = 0;
        size_t              moduleIndex       = 0;
        std::string         currentPath;
        ParticleEffectAsset currentAsset;
    };
} // namespace gts::tools
