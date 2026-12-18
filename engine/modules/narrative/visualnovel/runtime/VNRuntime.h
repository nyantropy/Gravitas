#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "VNCommandRegistry.h"
#include "VNStage.h"
#include "VNTypes.h"

namespace gts::vn
{
    enum class VNRuntimeStatus
    {
        Idle = 0,
        Running,
        WaitingForInput,
        WaitingForAnimation,
        WaitingForTimer,
        WaitingForChoice,
        WaitingForExternalCommand,
        Complete
    };

    struct VNRuntimeInput
    {
        float dt                 = 0.0f;
        bool  continuePressed    = false;
        int   clickedChoiceIndex = -1;
    };

    class VNRuntime
    {
        public:
        explicit VNRuntime(VNRuntimeConfig inConfig = {});

        void setConfig(const VNRuntimeConfig& inConfig);

        void setMotionProfile(const VNSpriteMotionProfile& inMotionProfile);

        const VNRuntimeConfig& getConfig() const;

        void start(const VNScript& inScript);

        void start(VNScript&& inScript);

        void stop();

        void resumeExternalCommand();

        void presentExternalDialogue(const std::string&                 speaker,
                                     const std::string&                 text,
                                     const std::vector<VNChoiceOption>& choices);

        void presentExternalStage();

        void stopExternalDialogue();

        bool isExternalDialogueActive() const;

        void update(const EcsControllerContext& ctx, const VNRuntimeInput& input);

        bool jumpToLabel(const std::string& label);

        bool isActive() const;

        bool isBlockingGameplayInput() const;

        VNRuntimeStatus getStatus() const;

        VNStage& getStage();

        const VNStage& getStage() const;

        VNDialogueState& getDialogue();

        const VNDialogueState& getDialogue() const;

        VNCommandRegistry& getCommandRegistry();

        const VNCommandRegistry& getCommandRegistry() const;

        private:
        VNRuntimeConfig       config;
        VNScript              script;
        VNStage               stage;
        VNDialogueState       dialogue;
        VNCommandRegistry     commandRegistry;
        VNSpriteMotionProfile motionProfile;
        VNRuntimeStatus       status                 = VNRuntimeStatus::Idle;
        size_t                cursor                 = 0;
        float                 waitRemainingSeconds   = 0.0f;
        bool                  externalDialogueActive = false;

        void updateWaitState(const VNRuntimeInput& input);

        void updateTypewriter(float dt);

        void revealDialogueText();

        void advanceDialogueInput();

        void choose(size_t index);

        void processCommands(const EcsControllerContext& ctx);

        void executeCommand(const EcsControllerContext& ctx, const VNCommand& command);

        void executeSay(const VNCommand& command);

        void executeShowSprite(const VNCommand& command);

        void executeSetBackground(const VNCommand& command);

        void executeAnimateSprite(const VNCommand& command);

        void executeChoice(const VNCommand& command);

        void executeCustom(const EcsControllerContext& ctx, const std::string& name, const VNCommand& command);

        void waitForAnimationIfRequested(const VNCommand& command);

        void completeScript();
    };
} // namespace gts::vn
