#include "DialogueSystem.h"

#include "DialogueContextHelpers.h"
#include "DialogueEvents.h"
#include "DialogueRegistry.h"
#include "DialogueRuntime.h"
#include "DialogueRuntimeComponent.h"
#include "EcsControllerContext.h"
#include "ECSWorld.h"

namespace gts::dialogue
{
    void DialogueSystem::update(const EcsControllerContext& ctx)
    {
        if (!ctx.world.hasAny<DialogueRuntimeComponent>())
            ctx.world.createSingleton<DialogueRuntimeComponent>();
        DialogueRuntime& runtime = ctx.world.getSingleton<DialogueRuntimeComponent>().runtime;

        if (ctx.world.hasAny<DialogueStartRequestComponent>())
        {
            DialogueStartRequestComponent& request = ctx.world.getSingleton<DialogueStartRequestComponent>();
            if (request.requested)
            {
                DialogueContext context = makeDialogueContext(ctx, runtime);
                if (request.useInlineGraph)
                    runtime.start(request.graph, context);
                else if (ctx.world.hasAny<DialogueGraphRegistryComponent>())
                {
                    const DialogueGraphRegistryComponent& registry =
                        ctx.world.getSingleton<DialogueGraphRegistryComponent>();
                    if (const DialogueGraph* graph = registry.findGraph(request.graphId))
                        runtime.start(*graph, context);
                }

                request.requested = false;
                request.graphId.clear();
                request.graph          = DialogueGraph{};
                request.useInlineGraph = false;
            }
        }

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
