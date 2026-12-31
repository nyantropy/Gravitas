#pragma once
#include "EngineToolViewportCameraControl.h"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include "SourceFile.h"
#include "EditHistory.h"
#include "ParticleEffectAsset.h"
#include "ParticleModuleAuthoring.h"

namespace gts::tools
{
    class ParticleEditorSession
    {
        public:
        struct Snapshot
        {
            ParticleEffectAsset effect;
            size_t              emitter;
            size_t              module;
        };
        EngineToolOrbitCameraState camera;
        bool                       canUndo(bool redo) const;
        bool                       undo(bool redo);
        bool                       hasAsset() const;
        bool                       isDirty() const;
        bool                       isPlaying() const;
        float                      timeScale() const;
        const std::string&         path() const;

        const ParticleEffectAsset& asset() const;

        size_t selectedEmitterIndex() const;
        size_t selectedModuleIndex() const;

        bool open(const std::string& path, std::string& status);

        static std::filesystem::path projectDirectory();

        void create(const std::filesystem::path& path, const std::string& name, const std::string& id);
        bool saveAs(std::string name, std::string& status);

        void followProjectFile(const std::filesystem::path& file);
        bool editable() const;
        bool save(std::string& status);

        bool reload(std::string& status);

        void togglePlayback(std::string& status);

        void selectEmitter(size_t index);

        void selectModule(size_t index);

        bool addEmitter(const std::string& name, bool duplicate, std::string& status);

        void renameEmitter(const std::string& name, std::string& status);

        bool removeEmitter(std::string& status);

        bool setSelectedModuleEnabled(bool enabled, std::string& status);

        static std::pair<float, float>
        floatParameterBounds(const gts::particles::ParticleModuleInstance&            module,
                             const gts::particles::ParticleModuleParameterDefinition& field);

        bool setModuleParameter(const std::string&                               parameterId,
                                std::variant<float, uint32_t, bool, std::string> value,
                                std::string&                                     status,
                                const std::string&                               moduleType = {});

        ParticleEffectEmitter* selectedEmitter();

        const ParticleEffectEmitter* selectedEmitter() const;

        const gts::particles::ParticleModuleInstance* selectedModule() const;

        void clampSelection();

        std::string title() const;

        private:
        bool writeAsset(std::string path, ParticleEffectAsset saveAsset, std::string& status);

        static void compileNewEmitter(ParticleEffectEmitter& emitter);

        bool                          loaded = false;
        EditHistory<Snapshot>         history;
        bool                          playbackPaused    = false;
        float                         playbackTimeScale = 1.0f;
        size_t                        emitterIndex      = 0;
        size_t                        moduleIndex       = 0;
        std::optional<SourceRevision> revision;
        std::string                   currentPath;
        ParticleEffectAsset           currentAsset;
    };
} // namespace gts::tools
