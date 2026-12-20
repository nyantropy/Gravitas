#include "VNSystem.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "TimeContext.h"
#include "ECSWorld.h"
#include "DialogueContextHelpers.h"
#include "DialogueRuntimeComponent.h"
#include "DialogueRuntime.h"
#include "DialogueSystem.h"
#include "InputBindingRegistry.h"
#include "InputBindingDisplay.h"
#include "RenderPassVisibilityComponent.h"
#include "InteractionFrontendSessionComponent.h"
#include "VNExternalPresentationComponent.h"
#include "VNPlaybackStateComponent.h"
#include "VNFrontend.h"
#include "VNPresentationState.h"

namespace gts::vn
{
    VNSystem::VNSystem(VNExecutionInputs inExecution, VNSystemConfig inConfig)
        : execution(std::move(inExecution)), runtime(inConfig.runtime),
          frontend(std::make_unique<VNFrontend>(inConfig.ui))
    {
        runtime.setMotionProfile(inConfig.ui.profile.motionProfile);
    }

    VNSystem::~VNSystem() = default;

    VNRuntime& VNSystem::getRuntime()
    {
        return runtime;
    }

    const VNRuntime& VNSystem::getRuntime() const
    {
        return runtime;
    }

    void VNSystem::start(const VNScript& script)
    {
        runtime.start(script);
    }

    void VNSystem::start(VNScript&& script)
    {
        runtime.start(std::move(script));
    }

    void VNSystem::update(const EcsControllerContext& ctx)
    {
        if (!ctx.world.hasConfiguredDefaultExecutionSelection())
            ctx.world.configureDefaultExecutionSelection(execution.defaultSelection);

        if (ctx.world.hasAny<gts::dialogue::DialogueRuntimeComponent>() &&
            ctx.world.getSingleton<gts::dialogue::DialogueRuntimeComponent>().runtime.isActive())
        {
            const bool acceptDialogueInput = runtime.isExternalDialogueActive();
            const bool continueInput       = acceptDialogueInput && continuePressed(ctx);
            const int  clickedChoiceIndex =
                frontend->consumeSelectedChoice(ctx, acceptDialogueInput && runtime.getConfig().capturePointerInput);

            auto& dialogueRuntime = ctx.world.getSingleton<gts::dialogue::DialogueRuntimeComponent>().runtime;
            gts::dialogue::DialogueContext dialogueContext = gts::dialogue::makeDialogueContext(ctx, dialogueRuntime);

            if (clickedChoiceIndex >= 0)
                dialogueRuntime.selectChoice(static_cast<std::size_t>(clickedChoiceIndex), dialogueContext);
            else if (continueInput && dialogueRuntime.getVisibleChoices().empty())
                dialogueRuntime.advance(dialogueContext);

            // A terminal choice can request its successor after DialogueSystem has run.
            if (!dialogueRuntime.isActive())
                gts::dialogue::DialogueSystem::startRequestedDialogue(ctx);

            VNRuntimeInput input;
            input.dt                 = ctx.time == nullptr ? 0.0f : ctx.time->unscaledDeltaTime;
            input.continuePressed    = false;
            input.clickedChoiceIndex = -1;

            if (dialogueRuntime.isActive())
            {
                dialogueRuntime.refreshVisibleChoices(dialogueContext);
                const gts::dialogue::DialogueNode* node = dialogueRuntime.getCurrentNode();
                if (node != nullptr)
                {
                    std::vector<VNChoiceOption> choices;
                    choices.reserve(dialogueRuntime.getVisibleChoices().size());
                    for (const gts::dialogue::DialogueVisibleChoice& choice : dialogueRuntime.getVisibleChoices())
                    {
                        choices.push_back(VNChoiceOption{choice.text, choice.targetNode});
                    }

                    runtime.presentExternalDialogue(node->speaker, node->text, choices);
                }
                const bool fullscreenPresentation = applyExternalPresentation(ctx.world);
                applyDialogueExecutionProfile(ctx.world, fullscreenPresentation);
                runtime.update(ctx, input);
            }
            else
            {
                if (interactionSessionActive(ctx.world))
                {
                    updateInteractionPresentation(ctx);
                    return;
                }

                resetExternalPresentation(ctx.world);
            }

            writePlaybackState(ctx.world);
            presentFrontend(ctx, dialogueRuntime.isActive() && dialogueRuntime.getVisibleChoices().empty());
            return;
        }

        if (interactionSessionActive(ctx.world))
        {
            updateInteractionPresentation(ctx);
            return;
        }

        resetExternalPresentation(ctx.world);

        VNRuntimeInput input;
        input.dt              = ctx.time == nullptr ? 0.0f : ctx.time->unscaledDeltaTime;
        input.continuePressed = continuePressed(ctx);

        input.clickedChoiceIndex =
            frontend->consumeSelectedChoice(ctx, runtime.isActive() && runtime.getConfig().capturePointerInput);

        runtime.update(ctx, input);
        writePlaybackState(ctx.world);

        presentFrontend(ctx, runtime.getStatus() == VNRuntimeStatus::WaitingForInput);
    }

    void VNSystem::resetExternalPresentation(ECSWorld& world)
    {
        runtime.stopExternalDialogue();
        resetRenderPassVisibilityIfNeeded(world);
        resetDialogueExecutionProfileIfNeeded(world);
        lastExternalPresentationRevision = 0;
    }

    void VNSystem::presentFrontend(const EcsControllerContext& ctx, bool continuationAvailable)
    {
        VNPresentationState presentation;
        presentation.active = runtime.isActive();
        if (presentation.active)
        {
            const VNStage& stage                  = runtime.getStage();
            presentation.background               = stage.getBackground();
            presentation.dimming                  = stage.getDimming();
            presentation.sprites                  = stage.spritesForRender();
            presentation.dialogue                 = runtime.getDialogue();
            presentation.continuePrompt.available = continuationAvailable;
            if (continuationAvailable && ctx.input != nullptr && !runtime.getConfig().continueAction.empty())
            {
                const std::vector<InputTrigger> triggers =
                    ctx.input->getTriggersForAction(runtime.getConfig().continueAction);
                if (!triggers.empty())
                    presentation.continuePrompt.bindingLabel = formatInputTrigger(triggers.front());
            }
        }
        frontend->present(ctx, std::move(presentation));
    }

    bool VNSystem::continuePressed(const EcsControllerContext& ctx) const
    {
        const std::string& action = runtime.getConfig().continueAction;
        if (ctx.input == nullptr || action.empty())
            return false;

        if (ctx.input->isPressed(action))
            return true;

        const std::optional<InputTrigger> lastPressed = ctx.input->getLastPressedTrigger();
        if (!lastPressed.has_value())
            return false;

        const std::vector<InputTrigger> triggers = ctx.input->getTriggersForAction(action);
        return std::find(triggers.begin(), triggers.end(), *lastPressed) != triggers.end();
    }

    bool VNSystem::interactionSessionActive(ECSWorld& world)
    {
        return world.hasAny<InteractionFrontendSessionComponent>() &&
               world.getSingleton<InteractionFrontendSessionComponent>().isInteractionViewActive();
    }

    void VNSystem::updateInteractionPresentation(const EcsControllerContext& ctx)
    {
        frontend->consumeSelectedChoice(ctx, false);
        const InteractionFrontendSessionComponent& session =
            ctx.world.getSingleton<InteractionFrontendSessionComponent>();

        const bool fullscreenPresentation = applyExternalPresentation(ctx.world);
        applyDialogueExecutionProfile(ctx.world, fullscreenPresentation);

        if (session.feedbackText.empty())
            runtime.presentExternalStage();
        else
            runtime.presentExternalDialogue(session.speakerName, session.feedbackText, {});

        VNRuntimeInput input;
        input.dt                 = ctx.time == nullptr ? 0.0f : ctx.time->unscaledDeltaTime;
        input.continuePressed    = false;
        input.clickedChoiceIndex = -1;
        runtime.update(ctx, input);

        writePlaybackState(ctx.world);
        presentFrontend(ctx, false);
    }

    bool VNSystem::applyExternalPresentation(ECSWorld& world)
    {
        VNStage& stage = runtime.getStage();

        if (!world.hasAny<VNExternalPresentationComponent>() ||
            !world.getSingleton<VNExternalPresentationComponent>().active)
        {
            stage.clearSprites();
            stage.clearBackgroundOverride();
            stage.setDimming(0.0f);
            resetRenderPassVisibilityIfNeeded(world);
            lastExternalPresentationRevision = 0;
            return false;
        }

        VNExternalPresentationComponent& presentation = world.getSingleton<VNExternalPresentationComponent>();

        if (presentation.revision != lastExternalPresentationRevision || !presentation.animationRequests.empty())
        {
            stage.setBackground(presentation.background);
            stage.setDimming(presentation.dimmingAlpha);
            stage.clearSprites();
            for (const VNExternalSprite& sprite : presentation.sprites)
            {
                stage.showSprite(sprite.id, sprite.sprite, sprite.appearDurationSeconds, sprite.appearEase);
            }

            for (const VNExternalSpriteAnimation& animation : presentation.animationRequests)
            {
                stage.shakeSprite(animation.spriteId,
                                  animation.durationSeconds,
                                  animation.intensity,
                                  animation.frequency,
                                  animation.ease);
            }
            presentation.animationRequests.clear();
            lastExternalPresentationRevision = presentation.revision;
        }

        if (!world.hasAny<RenderPassVisibilityComponent>())
            world.createSingleton<RenderPassVisibilityComponent>();

        RenderPassVisibilityComponent& visibility = world.getSingleton<RenderPassVisibilityComponent>();
        visibility.renderScene                    = !presentation.suppressSceneRendering;
        visibility.renderParticles                = !presentation.suppressParticles;
        renderPassVisibilityOverridden            = true;
        return presentation.suppressSceneRendering ||
               presentation.background.mode == VNBackgroundMode::FullscreenImage ||
               presentation.background.mode == VNBackgroundMode::SolidColor;
    }

    void VNSystem::resetRenderPassVisibilityIfNeeded(ECSWorld& world)
    {
        if (!renderPassVisibilityOverridden)
            return;

        if (world.hasAny<RenderPassVisibilityComponent>())
            world.getSingleton<RenderPassVisibilityComponent>() = RenderPassVisibilityComponent::allVisible();

        renderPassVisibilityOverridden = false;
    }

    void VNSystem::applyDialogueExecutionProfile(ECSWorld& world, bool fullscreenPresentation)
    {
        EcsExecutionSelection profile   = fullscreenPresentation ? execution.fullscreen : execution.overlay;
        const std::string     profileId = profile.id;

        if (executionProfilePushed && activeExecutionProfileId == profileId)
            return;

        resetDialogueExecutionProfileIfNeeded(world);
        if (executionProfilePushed)
            return;

        world.pushExecutionSelection(std::move(profile));
        activeExecutionProfileId = profileId;
        executionProfilePushed   = true;
    }

    void VNSystem::resetDialogueExecutionProfileIfNeeded(ECSWorld& world)
    {
        if (!executionProfilePushed)
            return;

        if (!world.popExecutionSelection(activeExecutionProfileId))
            return;

        activeExecutionProfileId.clear();
        executionProfilePushed = false;
    }

    void VNSystem::writePlaybackState(ECSWorld& world) const
    {
        if (!world.hasAny<VNPlaybackStateComponent>())
            world.createSingleton<VNPlaybackStateComponent>();

        VNPlaybackStateComponent& state = world.getSingleton<VNPlaybackStateComponent>();
        state.active                    = runtime.isActive();
        state.blockingGameplayInput     = runtime.isBlockingGameplayInput();
        state.waitingForInput           = runtime.getStatus() == VNRuntimeStatus::WaitingForInput;
        state.waitingForChoice          = runtime.getStatus() == VNRuntimeStatus::WaitingForChoice;
        state.waitingForAnimation       = runtime.getStatus() == VNRuntimeStatus::WaitingForAnimation;
        state.status                    = runtime.getStatus();
    }
} // namespace gts::vn
