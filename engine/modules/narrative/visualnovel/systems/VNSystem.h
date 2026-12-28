#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "ECSControllerSystem.h"
#include "DialoguePlayback.h"
#include "VNDialogueUiConfig.h"
#include "VNExecutionInputs.h"
#include "VNRuntime.h"
#include "VNTypes.h"

class ECSWorld;

namespace gts::vn
{
    class VNFrontend;

    struct VNSystemConfig
    {
        VNRuntimeConfig    runtime;
        VNDialogueUiConfig ui;
    };

    class VNSystem : public ECSControllerSystem
    {
        public:
        explicit VNSystem(VNExecutionInputs inExecution, VNSystemConfig inConfig = {});

        ~VNSystem() override;

        VNRuntime& getRuntime();

        const VNRuntime& getRuntime() const;

        void start(const VNScript& script);

        void start(VNScript&& script);

        void update(const EcsControllerContext& ctx) override;

        private:
        DialoguePlayback            playback;
        VNExecutionInputs           execution;
        VNRuntime                   runtime;
        std::unique_ptr<VNFrontend> frontend;
        bool                        renderPassVisibilityOverridden = false;
        bool                        executionProfilePushed         = false;
        std::string                 activeExecutionProfileId;
        uint64_t                    lastExternalPresentationRevision = 0;

        void resetExternalPresentation(ECSWorld& world);

        void presentFrontend(const EcsControllerContext& ctx, bool continuationAvailable);

        bool continuePressed(const EcsControllerContext& ctx) const;

        static bool interactionSessionActive(ECSWorld& world);

        void updateInteractionPresentation(const EcsControllerContext& ctx);

        bool applyExternalPresentation(ECSWorld& world);

        void setRenderVisibility(ECSWorld& world, bool scene, bool particles);

        void resetRenderPassVisibilityIfNeeded(ECSWorld& world);

        void applyDialogueExecutionProfile(ECSWorld& world, bool fullscreenPresentation);

        void resetDialogueExecutionProfileIfNeeded(ECSWorld& world);

        void writePlaybackState(ECSWorld& world) const;
    };
} // namespace gts::vn
