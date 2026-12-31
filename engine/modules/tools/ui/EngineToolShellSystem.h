#pragma once
#include <cstddef>
#include <filesystem>
#include "EngineToolWorkspaceComponent.h"
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "AssetBrowserSession.h"
#include "BitmapFont.h"
#include "ECSControllerSystem.h"
#include "EngineToolInputCaptureSystem.h"
#include "EngineToolPreviewCoordinator.h"
#include "DirectoryListing.h"
#include "DialogueEditorSession.h"
#include "MarkerToolCatalog.h"
#include "ParticleEditorSession.h"
#include "ToolCommand.h"
#include "ToolPane.h"
#include "WorldEditorSession.h"
#include "ToolWorkspace.h"
#include "UiComposition.h"
class ECSWorld;
namespace gts::tools
{
    struct EngineToolStateComponent;
    struct ToolPreviewInputs;
    struct ToolStartupOptions;
} // namespace gts::tools

namespace gts::tools
{
    class EngineToolShellSystem : public ECSControllerSystem
    {
        public:
        EngineToolShellSystem(const ToolPreviewInputs& preview,
                              DialogueEditorSession    dialogue,
                              MarkerToolCatalog        markers,
                              std::filesystem::path    layoutPath);

        void resetScene(const ToolPreviewInputs& preview);

        bool updateDialoguePreview(UiSystem& ui, float dt);
        void update(const EcsControllerContext& ctx) override;

        void prepare(const EcsControllerContext& ctx, EngineToolStateComponent& state);

        bool applyCommands(const EcsControllerContext& ctx);

        void shutdown();

        std::string applyStartupOptions(const ToolStartupOptions& options);

        private:
        static constexpr const char*      PropertyEmitterEnabled      = "particle.emitter.enabled";
        static constexpr const char*      PropertyEmitterMaxParticles = "particle.emitter.maxParticles";
        static constexpr const char*      PropertyEmitterEmissionRate = "particle.emitter.emissionRate";
        static constexpr const char*      PropertyEmitterLifetimeMin  = "particle.emitter.lifetimeMin";
        static constexpr const char*      PropertyEmitterLifetimeMax  = "particle.emitter.lifetimeMax";
        static constexpr const char*      PropertyModuleEnabled       = "particle.module.enabled";
        static constexpr std::string_view PropertyModuleParameter     = "particle.module.parameter.";
        static constexpr std::string_view PropertyModuleEnum          = "particle.module.enum.";

        BitmapFont                             font;
        bool                                   fontReady = false;
        std::optional<CreatePurpose>           requestCreate;
        std::vector<gts::ui::UiDropdownOption> pivotChoices;
        void                  returnFromEffect(const EcsControllerContext&, EngineToolStateComponent&, bool saved);
        std::filesystem::path layoutPath;
        ToolDockSettings      dockSettings;
        bool                  layoutLoaded              = false;
        bool                  maximized                 = false;
        bool                  pendingAssetPlacement     = false;
        bool                  shellActive               = false;
        uint64_t              lastVisibilityToggleFrame = std::numeric_limits<uint64_t>::max();
        UiSurfaceId           previewSurface            = UI_INVALID_SURFACE;
        UiCompositionId       previewControls           = UI_INVALID_COMPOSITION;
        UiSurfaceId           shellSurface              = UI_INVALID_SURFACE;
        UiCompositionId       shellComposition          = UI_INVALID_COMPOSITION;
        ToolWorkspace         activeWorkspace           = ToolWorkspace::World;

        DirectoryListing                   runtimeEffects{".json"};
        std::vector<ToolSelectableRowData> effectRows;
        std::map<std::string, std::string> runtimeEffectPaths;
        bool                               editingEffect = false;
        struct EffectSelection
        {
            size_t emitter;
            size_t module;
        };
        std::optional<EffectSelection> initialEffectSelection;

        float                                        listingRefreshSeconds = 0.0f;
        AssetBrowserSession                          assetSession;
        DialogueEditorSession                        dialogueSession;
        std::shared_ptr<const MarkerToolCatalog>     markerCatalog;
        std::vector<ToolCommand>                     stageCommands;
        WorldEditorSession                           worldEditor;
        std::optional<WorldReload>                   pendingReload;
        ParticleEditorSession                        particleSession;
        std::map<std::string, ParticleEditorSession> inactiveEffects;
        bool                                         focusEffect(const std::string& path, std::string& status);
        void                                         activateEffect(ParticleEditorSession effect);
        EngineToolInputCaptureSystem                 inputCapture;
        EngineToolPreviewCoordinator                 previewCoordinator;

        void publishWorkspace(const EcsControllerContext& ctx, bool active);

        void
        fillView(const EcsControllerContext& ctx, const EngineToolStateComponent& state, ToolShellView& view) const;

        void fillAssetRows(ToolShellView& view) const;

        void fillParticleRows(ToolShellView& view) const;

        void fillPreviewSummary(const EcsControllerContext& ctx, ToolShellView& view) const;

        void fillPropertySections(ToolShellView& view) const;

        bool applyPropertyEdit(const ToolCommand& command, std::string& status);

        static std::string assetMaterialModeSummary(assets::AssetMaterialMode mode);

        static std::string vec3Text(const glm::vec3& value);

        static std::string boundsText(const assets::AssetManifestBounds& bounds);

        static std::string parameterValueText(const gts::particles::ParticleModuleParameter&           parameter,
                                              const gts::particles::ParticleModuleParameterDefinition* definition);

        void refreshEffectRows(ECSWorld& world);
    };
} // namespace gts::tools
