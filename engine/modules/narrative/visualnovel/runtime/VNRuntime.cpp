#include "VNRuntime.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace gts::vn
{
    VNRuntime::VNRuntime(VNRuntimeConfig inConfig) : config(std::move(inConfig)) {}

    void VNRuntime::setConfig(const VNRuntimeConfig& inConfig)
    {
        config                                 = inConfig;
        dialogue.typewriterCharactersPerSecond = config.typewriterCharactersPerSecond;
    }

    void VNRuntime::setMotionProfile(const VNSpriteMotionProfile& inMotionProfile)
    {
        motionProfile = inMotionProfile;
    }

    const VNRuntimeConfig& VNRuntime::getConfig() const
    {
        return config;
    }

    void VNRuntime::start(const VNScript& inScript)
    {
        VNScript ownedScript = inScript;
        start(std::move(ownedScript));
    }

    void VNRuntime::start(VNScript&& inScript)
    {
        script               = std::move(inScript);
        cursor               = 0;
        waitRemainingSeconds = 0.0f;
        status               = VNRuntimeStatus::Running;
        dialogue.clear();
        dialogue.typewriterCharactersPerSecond = config.typewriterCharactersPerSecond;
    }

    void VNRuntime::stop()
    {
        status                 = VNRuntimeStatus::Idle;
        externalDialogueActive = false;
        cursor                 = 0;
        waitRemainingSeconds   = 0.0f;
        dialogue.clear();
        stage.clear();
    }

    void VNRuntime::resumeExternalCommand()
    {
        if (status == VNRuntimeStatus::WaitingForExternalCommand)
            status = VNRuntimeStatus::Running;
    }

    void VNRuntime::presentExternalDialogue(const std::string&                 speaker,
                                            const std::string&                 text,
                                            const std::vector<VNChoiceOption>& choices)
    {
        externalDialogueActive            = true;
        const bool textChanged            = dialogue.speaker != speaker || dialogue.text != text;
        dialogue.visible                  = true;
        dialogue.speaker                  = speaker;
        dialogue.text                     = text;
        dialogue.choices                  = choices;
        dialogue.waitingForContinue       = choices.empty();
        dialogue.continueIndicatorVisible = choices.empty() && dialogue.visibleCharacters >= dialogue.text.size();

        if (textChanged)
        {
            dialogue.visibleText.clear();
            dialogue.visibleCharacters             = 0;
            dialogue.typewriterAccumulator         = 0.0f;
            dialogue.typewriterCharactersPerSecond = config.typewriterCharactersPerSecond;
        }

        status = choices.empty() ? VNRuntimeStatus::WaitingForInput : VNRuntimeStatus::WaitingForChoice;
    }

    void VNRuntime::presentExternalStage()
    {
        externalDialogueActive = true;
        dialogue.clear();
        status = VNRuntimeStatus::WaitingForExternalCommand;
    }

    void VNRuntime::stopExternalDialogue()
    {
        if (externalDialogueActive)
        {
            stop();
        }
    }

    bool VNRuntime::isExternalDialogueActive() const
    {
        return externalDialogueActive;
    }

    VNPresentationState VNRuntime::presentationState() const
    {
        VNPresentationState state;
        state.active = isActive();
        if (state.active)
        {
            state.background = stage.getBackground();
            state.dimming    = stage.getDimming();
            state.sprites    = stage.spritesForRender();
            state.dialogue   = dialogue;
        }
        return state;
    }

    void VNRuntime::updatePresentation(float dt)
    {
        dt = std::max(0.f, dt);
        stage.update(dt);
        if (dialogue.visible && !dialogue.text.empty())
        {
            if (dialogue.visibleCharacters >= dialogue.text.size())
            {
                dialogue.visibleText              = dialogue.text;
                dialogue.continueIndicatorVisible = status == VNRuntimeStatus::WaitingForInput;
            }
            else if (dialogue.typewriterCharactersPerSecond <= 0.0f)
            {
                revealDialogueText();
            }
            else
            {
                dialogue.typewriterAccumulator += dt * dialogue.typewriterCharactersPerSecond;
                const std::size_t visible =
                    std::min(dialogue.text.size(), static_cast<std::size_t>(dialogue.typewriterAccumulator));
                if (visible != dialogue.visibleCharacters)
                {
                    dialogue.visibleCharacters = visible;
                    dialogue.visibleText       = dialogue.text.substr(0, dialogue.visibleCharacters);
                }
                dialogue.continueIndicatorVisible =
                    status == VNRuntimeStatus::WaitingForInput && dialogue.visibleCharacters >= dialogue.text.size();
            }
        }
    }

    void VNRuntime::update(const EcsControllerContext& ctx, const VNRuntimeInput& input)
    {
        if (status == VNRuntimeStatus::Idle || status == VNRuntimeStatus::Complete)
            return;

        updatePresentation(input.dt);

        switch (status)
        {
        case VNRuntimeStatus::WaitingForTimer:
            waitRemainingSeconds -= input.dt;
            if (waitRemainingSeconds <= 0.0f)
                status = VNRuntimeStatus::Running;
            break;
        case VNRuntimeStatus::WaitingForAnimation:
            if (!stage.hasActiveTweens())
                status = VNRuntimeStatus::Running;
            break;
        case VNRuntimeStatus::WaitingForInput:
            if (input.continuePressed)
            {
                if (dialogue.visibleCharacters < dialogue.text.size())
                    revealDialogueText();
                else
                {
                    dialogue.waitingForContinue       = false;
                    dialogue.continueIndicatorVisible = false;
                    status                            = VNRuntimeStatus::Running;
                }
            }
            break;
        case VNRuntimeStatus::WaitingForChoice:
            if (input.clickedChoiceIndex >= 0 &&
                static_cast<std::size_t>(input.clickedChoiceIndex) < dialogue.choices.size())
            {
                const std::string targetLabel =
                    dialogue.choices[static_cast<std::size_t>(input.clickedChoiceIndex)].targetLabel;
                dialogue.choices.clear();
                dialogue.visible                  = false;
                dialogue.waitingForContinue       = false;
                dialogue.continueIndicatorVisible = false;
                if (!targetLabel.empty())
                    jumpToLabel(targetLabel);
                else
                    status = VNRuntimeStatus::Running;
            }
            break;
        default:
            break;
        }

        constexpr std::size_t MaxCommandsPerFrame = 512;
        std::size_t           processed           = 0;
        while (status == VNRuntimeStatus::Running)
        {
            if (cursor >= script.commands.size())
            {
                completeScript();
                return;
            }
            if (++processed > MaxCommandsPerFrame)
            {
                status = VNRuntimeStatus::WaitingForExternalCommand;
                return;
            }

            const VNCommand command = script.commands[cursor++];
            switch (command.type)
            {
            case VNCommandType::Say:
            {
                dialogue.visible = true;
                dialogue.speaker = command.speaker;
                dialogue.text    = command.text;
                dialogue.visibleText.clear();
                dialogue.choices.clear();
                dialogue.visibleCharacters     = 0;
                dialogue.typewriterAccumulator = 0.0f;
                dialogue.typewriterCharactersPerSecond =
                    command.durationSeconds > 0.0f ? static_cast<float>(command.text.size()) / command.durationSeconds
                                                   : config.typewriterCharactersPerSecond;
                dialogue.waitingForContinue       = true;
                dialogue.continueIndicatorVisible = false;
                status                            = VNRuntimeStatus::WaitingForInput;
            }
            break;
            case VNCommandType::ShowSprite:
            {
                VNSprite sprite;
                sprite.imageAsset = command.imageAsset;
                sprite.expression = command.expression;
                sprite.position   = command.position;
                sprite.size       = command.size;
                sprite.scale      = command.scale;
                sprite.rotation   = command.rotation;
                sprite.alpha      = command.alpha;
                sprite.zOrder     = command.zOrder;
                sprite.visible    = true;

                stage.showSprite(command.target, sprite, command.durationSeconds, command.ease);
                waitForAnimationIfRequested(command);
            }
            break;
            case VNCommandType::HideSprite:
                stage.hideSprite(command.target, command.durationSeconds, command.ease);
                waitForAnimationIfRequested(command);
                break;
            case VNCommandType::MoveSprite:
                stage.moveSprite(command.target, command.position, command.durationSeconds, command.ease);
                waitForAnimationIfRequested(command);
                break;
            case VNCommandType::FadeSprite:
                stage.fadeSprite(command.target, command.alpha, command.durationSeconds, command.ease);
                waitForAnimationIfRequested(command);
                break;
            case VNCommandType::ScaleSprite:
                stage.scaleSprite(command.target, command.scale, command.durationSeconds, command.ease);
                waitForAnimationIfRequested(command);
                break;
            case VNCommandType::RotateSprite:
                stage.rotateSprite(command.target, command.rotation, command.durationSeconds, command.ease);
                waitForAnimationIfRequested(command);
                break;
            case VNCommandType::ShakeSprite:
                stage.shakeSprite(
                    command.target, command.durationSeconds, command.intensity, command.frequency, command.ease);
                waitForAnimationIfRequested(command);
                break;
            case VNCommandType::AnimateSprite:
            {
                const std::string presetName = !command.presetName.empty() ? command.presetName : command.commandName;
                const VNSpriteMotionPreset* preset = motionProfile.findPreset(presetName);
                const VNSprite*             sprite = stage.findSprite(command.target);
                if (preset == nullptr || sprite == nullptr)
                    break;

                const float duration =
                    command.durationSeconds > 0.0f ? command.durationSeconds : preset->durationSeconds;

                if (preset->positionOffset.x != 0.0f || preset->positionOffset.y != 0.0f)
                    stage.moveSprite(command.target, sprite->position + preset->positionOffset, duration, preset->ease);

                if (preset->scaleOffset.x != 0.0f || preset->scaleOffset.y != 0.0f)
                    stage.scaleSprite(command.target, sprite->scale + preset->scaleOffset, duration, preset->ease);

                if (preset->rotationOffset != 0.0f)
                    stage.rotateSprite(
                        command.target, sprite->rotation + preset->rotationOffset, duration, preset->ease);

                if (preset->alphaOffset != 0.0f)
                    stage.fadeSprite(command.target,
                                     std::clamp(sprite->alpha + preset->alphaOffset, 0.0f, 1.0f),
                                     duration,
                                     preset->ease);

                if ((command.waitForCompletion || preset->waitForCompletion) && duration > 0.0f)
                    status = VNRuntimeStatus::WaitingForAnimation;
            }
            break;
            case VNCommandType::ChangeExpression:
                stage.changeExpression(command.target, command.imageAsset, command.expression);
                break;
            case VNCommandType::SetBackground:
            {
                VNBackground background = command.background;
                if (!command.imageAsset.empty())
                {
                    background.mode       = VNBackgroundMode::FullscreenImage;
                    background.imageAsset = command.imageAsset;
                }

                stage.setBackground(background);
            }
            break;
            case VNCommandType::SetDimming:
                stage.setDimming(command.alpha, command.durationSeconds, command.ease);
                waitForAnimationIfRequested(command);
                break;
            case VNCommandType::Wait:
                waitRemainingSeconds = std::max(0.0f, command.durationSeconds);
                if (waitRemainingSeconds > 0.0f)
                    status = VNRuntimeStatus::WaitingForTimer;
                break;
            case VNCommandType::Choice:
            {
                dialogue.visible                  = true;
                dialogue.speaker                  = command.speaker;
                dialogue.text                     = command.text;
                dialogue.visibleText              = command.text;
                dialogue.visibleCharacters        = command.text.size();
                dialogue.typewriterAccumulator    = static_cast<float>(dialogue.visibleCharacters);
                dialogue.choices                  = command.choices;
                dialogue.waitingForContinue       = false;
                dialogue.continueIndicatorVisible = false;
                status                            = VNRuntimeStatus::WaitingForChoice;
            }
            break;
            case VNCommandType::Jump:
                jumpToLabel(command.label);
                break;
            case VNCommandType::PlaySound:
                executeCustom(ctx, "play_sound", command);
                break;
            case VNCommandType::Custom:
                executeCustom(ctx, command.commandName, command);
                break;
            }
        }
    }

    bool VNRuntime::jumpToLabel(const std::string& label)
    {
        std::size_t nextCursor = 0;
        if (!script.findLabel(label, nextCursor))
            return false;

        cursor = nextCursor;
        status = VNRuntimeStatus::Running;
        return true;
    }

    bool VNRuntime::isActive() const
    {
        return status != VNRuntimeStatus::Idle && status != VNRuntimeStatus::Complete;
    }

    bool VNRuntime::isBlockingGameplayInput() const
    {
        return isActive() && config.blockGameplayInput;
    }

    VNRuntimeStatus VNRuntime::getStatus() const
    {
        return status;
    }

    VNStage& VNRuntime::getStage()
    {
        return stage;
    }

    const VNStage& VNRuntime::getStage() const
    {
        return stage;
    }

    VNDialogueState& VNRuntime::getDialogue()
    {
        return dialogue;
    }

    const VNDialogueState& VNRuntime::getDialogue() const
    {
        return dialogue;
    }

    VNCommandRegistry& VNRuntime::getCommandRegistry()
    {
        return commandRegistry;
    }

    const VNCommandRegistry& VNRuntime::getCommandRegistry() const
    {
        return commandRegistry;
    }

    void VNRuntime::revealDialogueText()
    {
        dialogue.visibleCharacters        = dialogue.text.size();
        dialogue.visibleText              = dialogue.text;
        dialogue.typewriterAccumulator    = static_cast<float>(dialogue.visibleCharacters);
        dialogue.continueIndicatorVisible = status == VNRuntimeStatus::WaitingForInput;
    }

    void VNRuntime::executeCustom(const EcsControllerContext& ctx, const std::string& name, const VNCommand& command)
    {
        if (name.empty())
            return;

        const VNCommandExecutionContext commandCtx{.runtime = *this, .stage = stage, .frame = ctx};
        const VNCommandResult           result = commandRegistry.execute(name, commandCtx, command);

        if (result.stopScript)
        {
            completeScript();
            return;
        }

        if (!result.jumpLabel.empty())
            jumpToLabel(result.jumpLabel);

        if (!result.complete)
            status = VNRuntimeStatus::WaitingForExternalCommand;
    }

    void VNRuntime::waitForAnimationIfRequested(const VNCommand& command)
    {
        if (command.waitForCompletion && command.durationSeconds > 0.0f)
            status = VNRuntimeStatus::WaitingForAnimation;
    }

    void VNRuntime::completeScript()
    {
        status               = VNRuntimeStatus::Complete;
        cursor               = script.commands.size();
        waitRemainingSeconds = 0.0f;
        dialogue.clear();
    }
} // namespace gts::vn
