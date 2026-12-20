#include "DialogueSystem.h"

#include <utility>

#include "DialogueContextHelpers.h"
#include "DialogueEvents.h"
#include "DialogueRegistry.h"
#include "DialogueRuntime.h"
#include "DialogueRuntimeComponent.h"
#include "EcsControllerContext.h"
#include "ECSWorld.h"

namespace gts::dialogue
{
    void DialogueSystem::startRequestedDialogue(const EcsControllerContext& ctx)
    {
        if (!ctx.world.hasAny<DialogueStartRequestComponent>())
            return;

        auto& pending = ctx.world.getSingleton<DialogueStartRequestComponent>();
        if (!pending.requested || !ctx.world.hasAny<DialogueRuntimeComponent>())
            return;

        // Entry actions can enqueue another request. Consume only the current one.
        auto  request = std::exchange(pending, DialogueStartRequestComponent{});
        auto& runtime = ctx.world.getSingleton<DialogueRuntimeComponent>().runtime;
        if (request.useInlineGraph)
        {
            runtime.start(std::move(request.graph), makeDialogueContext(ctx, runtime));
            return;
        }

        if (!ctx.world.hasAny<DialogueGraphRegistryComponent>())
            return;

        const auto& registry = ctx.world.getSingleton<DialogueGraphRegistryComponent>();
        if (const DialogueGraph* graph = registry.findGraph(request.graphId))
            runtime.start(*graph, makeDialogueContext(ctx, runtime));
    }

    void DialogueSystem::update(const EcsControllerContext& ctx)
    {
        if (!ctx.world.hasAny<DialogueRuntimeComponent>())
            ctx.world.createSingleton<DialogueRuntimeComponent>();
        startRequestedDialogue(ctx);

        const auto&    runtime  = ctx.world.getSingleton<DialogueRuntimeComponent>().runtime;
        const bool     active   = runtime.isActive();
        const uint64_t revision = runtime.getRevision();
        if (active && !previouslyActive)
        {
            lastStartedGraphId = runtime.getGraph().id;
            ctx.world.publish(DialogueStartedEvent{runtime.getGraph().id, runtime.getCurrentNodeId()});
        }

        if (active && revision != lastPublishedRevision)
        {
            const DialogueNode* node = runtime.getCurrentNode();
            if (node != nullptr)
            {
                ctx.world.publish(DialogueNodeChangedEvent{runtime.getGraph().id, node->id, node->speaker, node->text});
                ctx.world.publish(
                    DialogueChoicesChangedEvent{runtime.getGraph().id, node->id, runtime.getVisibleChoices()});
            }
        }

        if (!active && previouslyActive)
        {
            ctx.world.publish(DialogueEndedEvent{lastStartedGraphId});
            lastStartedGraphId.clear();
        }
        previouslyActive      = active;
        lastPublishedRevision = revision;
    }
} // namespace gts::dialogue
