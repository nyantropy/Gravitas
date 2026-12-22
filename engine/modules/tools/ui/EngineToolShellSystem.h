#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>
#include "AssetBrowserSession.h"
#include "BitmapFont.h"
#include "ECSControllerSystem.h"
#include "EngineToolInputCaptureSystem.h"
#include "EngineToolPreviewCoordinator.h"
#include "DirectoryListing.h"
#include "ParticleEditorSession.h"
#include "ToolCommand.h"
#include "ToolPane.h"
#include "WorldEditorSession.h"
#include "ToolWorkspace.h"
#include "UiComposition.h"
class ECSWorld;
class IUiResourceProvider;
namespace gts::tools
{
    class EngineToolShellComposition;
    struct EngineToolStateComponent;
    struct EngineToolWorkspaceComponent;
    struct ToolPreviewInputs;
    struct ToolStartupOptions;
} // namespace gts::tools

namespace gts::tools
{
    class EngineToolShellSystem : public ECSControllerSystem
    {
        public:
        explicit EngineToolShellSystem(const ToolPreviewInputs& preview);

        void resetScene(const ToolPreviewInputs& preview);

        void update(const EcsControllerContext& ctx) override;

        void prepare(const EcsControllerContext& ctx, EngineToolStateComponent& state);

        void shutdown();

        std::string applyStartupOptions(const ToolStartupOptions& options);

        private:

        static constexpr const char* PropertyEmitterEnabled      = "particle.emitter.enabled";
        static constexpr const char* PropertyEmitterMaxParticles = "particle.emitter.maxParticles";
        static constexpr const char* PropertyEmitterEmissionRate = "particle.emitter.emissionRate";
        static constexpr const char* PropertyEmitterLifetimeMin  = "particle.emitter.lifetimeMin";
        static constexpr const char* PropertyEmitterLifetimeMax  = "particle.emitter.lifetimeMax";
        static constexpr const char* PropertyModuleEnabled       = "particle.module.enabled";
        static constexpr std::string_view PropertyModuleParameter = "particle.module.parameter.";
        static constexpr std::string_view PropertyModuleEnum          = "particle.module.enum.";

        BitmapFont      font;
        bool            fontReady                 = false;
        bool            shellActive               = false;
        uint64_t        lastVisibilityToggleFrame = std::numeric_limits<uint64_t>::max();
        UiCompositionId shellComposition          = UI_INVALID_COMPOSITION;
        ToolWorkspace   activeWorkspace           = ToolWorkspace::World;

        DirectoryListing                   particleFiles{".json"};
        std::vector<ToolSelectableRowData> effectRows;

        float                        listingRefreshSeconds = 0.0f;
        AssetBrowserSession          assetSession;
        WorldEditorSession           worldEditor;
        ParticleEditorSession        particleSession;
        EngineToolInputCaptureSystem inputCapture;
        EngineToolPreviewCoordinator previewCoordinator;

        void publishWorkspace(const EcsControllerContext& ctx, bool active);

        bool tryLoadFont(IUiResourceProvider& resources, const std::string& path);

        void processCommands(const EcsControllerContext& ctx,
                             EngineToolStateComponent&   state,
                             EngineToolShellComposition& shell);

        ToolShellView buildView(const EcsControllerContext&         ctx,
                                const EngineToolStateComponent&     state,
                                const EngineToolWorkspaceComponent& workspace);

        void fillAssetRows(ToolShellView& view) const;


        void fillParticleRows(ToolShellView& view) const;

        void fillPreviewSummary(const EcsControllerContext& ctx, ToolShellView& view) const;

        void fillPropertySections(ToolShellView& view) const;

        bool applyPropertyEdit(const ToolCommand& command, std::string& status);

        static std::string assetMaterialModeSummary(AssetMaterialMode mode);

        static std::string vec3Text(const glm::vec3& value);

        static std::string boundsText(const AssetManifestBounds& bounds);

        static std::string parameterValueText(const gts::particles::ParticleModuleParameter&           parameter,
                                              const gts::particles::ParticleModuleParameterDefinition* definition);

        void refreshEffectRows(ECSWorld& world);
    };
} // namespace gts::tools
