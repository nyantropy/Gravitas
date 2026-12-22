#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <string>
#include <vector>
#include "AssetBrowserSession.h"
#include "BitmapFont.h"
#include "ECSControllerSystem.h"
#include "EngineToolInputCaptureSystem.h"
#include "EngineToolPreviewCoordinator.h"
#include "ParticleEditorSession.h"
#include "ToolCommand.h"
#include "ToolPane.h"
#include "ToolPropertyTypes.h"
#include "ToolWorkspace.h"
#include "UiComposition.h"
class ECSWorld;
namespace gts::tools
{
    class EngineToolShellComposition;
    struct EngineToolStateComponent;
    struct EngineToolWorkspaceComponent;
    struct ToolStartupOptions;
} // namespace gts::tools

namespace gts::tools
{
    class EngineToolShellSystem : public ECSControllerSystem
    {
        public:
        explicit EngineToolShellSystem(const gts::rendering::RendererExecutionInputs& execution,
                                       ToolWorkspace workspace = ToolWorkspace::Particles);

        void update(const EcsControllerContext& ctx) override;

        void prepareVisibility(const EcsControllerContext& ctx);

        void shutdown();

        ToolWorkspace currentWorkspace() const;

        std::string applyStartupOptions(const ToolStartupOptions& options);

        private:
        static constexpr size_t ScenePageSize   = 10;
        static constexpr size_t EffectPageSize  = 6;
        static constexpr size_t AssetPageSize   = 10;
        static constexpr size_t EmitterPageSize = 5;
        static constexpr size_t ModulePageSize  = 4;

        static constexpr const char* PropertyEmitterEnabled      = "particle.emitter.enabled";
        static constexpr const char* PropertyEmitterMaxParticles = "particle.emitter.maxParticles";
        static constexpr const char* PropertyEmitterEmissionRate = "particle.emitter.emissionRate";
        static constexpr const char* PropertyEmitterLifetimeMin  = "particle.emitter.lifetimeMin";
        static constexpr const char* PropertyEmitterLifetimeMax  = "particle.emitter.lifetimeMax";
        static constexpr const char* PropertyModuleEnabled       = "particle.module.enabled";

        BitmapFont      font;
        bool            fontReady                 = false;
        bool            toolsContextRequested     = false;
        uint64_t        lastVisibilityToggleFrame = std::numeric_limits<uint64_t>::max();
        UiCompositionId shellComposition          = UI_INVALID_COMPOSITION;
        ToolWorkspace   activeWorkspace;

        std::vector<std::string> effectPaths;
        size_t                   sceneOffset  = 0;
        size_t                   effectOffset = 0;
        size_t                   assetOffset  = 0;

        AssetBrowserSession          assetSession;
        ParticleEditorSession        particleSession;
        EngineToolInputCaptureSystem inputCapture;
        EngineToolPreviewCoordinator previewCoordinator;

        static EngineToolStateComponent& ensureState(ECSWorld& world);

        static std::string workspaceStatus(ToolWorkspace workspace);

        void processVisibilityToggle(const EcsControllerContext& ctx, EngineToolStateComponent& state);

        void deactivate(const EcsControllerContext& ctx);

        void setToolsInputContext(const EcsControllerContext& ctx, bool enabled);

        EngineToolWorkspaceComponent& publishWorkspace(const EcsControllerContext& ctx, bool active);

        bool tryLoadFont(const EcsControllerContext& ctx, const std::string& path);

        void processCommands(const EcsControllerContext& ctx,
                             EngineToolStateComponent&   state,
                             EngineToolShellComposition& shell);

        ToolShellView buildView(const EcsControllerContext&         ctx,
                                const EngineToolStateComponent&     state,
                                const EngineToolWorkspaceComponent& workspace);

        void fillSceneRows(const EcsControllerContext& ctx, ToolShellView& view);

        void fillEffectRows(ToolShellView& view);

        void fillAssetRows(ToolShellView& view) const;

        void fillSelectedAsset(ToolShellView& view) const;

        void fillParticleRows(ToolShellView& view) const;

        void fillPreviewSummary(const EcsControllerContext& ctx, ToolShellView& view) const;

        void fillPropertySections(ToolShellView& view) const;

        bool applyPropertyEdit(const ToolCommand& command, std::string& status);

        void fillDiagnostics(ToolShellView& view) const;

        static ToolCommand propertyEditCommand(const std::string& id);

        static ToolPropertyDescriptor
        readOnlyProperty(const std::string& id, const std::string& displayName, const std::string& value);

        static std::string assetDisplayName(const AssetBrowserEntry& asset);

        static std::string assetMaterialModeSummary(AssetMaterialMode mode);

        static std::string vec3Text(const glm::vec3& value);

        static std::string boundsText(const AssetManifestBounds& bounds);

        static ToolPropertyDescriptor boolProperty(const std::string& id, const std::string& displayName, bool value);

        static ToolPropertyDescriptor floatProperty(const std::string& id,
                                                    const std::string& displayName,
                                                    float              value,
                                                    float              minValue,
                                                    float              maxValue,
                                                    float              step);

        static ToolPropertyDescriptor uintProperty(const std::string& id,
                                                   const std::string& displayName,
                                                   uint32_t           value,
                                                   uint32_t           minValue,
                                                   uint32_t           maxValue,
                                                   uint32_t           step);

        static const gts::particles::ParticleModuleParameterDefinition*
                           findParameterDefinition(const gts::particles::ParticleModuleInstance&  module,
                                                   const gts::particles::ParticleModuleParameter& parameter);
        static std::string parameterLabel(const gts::particles::ParticleModuleInstance&  module,
                                          const gts::particles::ParticleModuleParameter& parameter);

        static std::string parameterValueText(const gts::particles::ParticleModuleInstance&  module,
                                              const gts::particles::ParticleModuleParameter& parameter);

        void collectEffectPaths(ECSWorld& world);

        void scanParticleEffectDirectory(const std::filesystem::path& rootPath);
    };
} // namespace gts::tools
