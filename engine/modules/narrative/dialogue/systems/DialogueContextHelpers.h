#pragma once

struct EcsControllerContext;

namespace gts::dialogue
{
    struct DialogueContext;
    class DialogueRuntime;

    DialogueContext makeDialogueContext(const EcsControllerContext& ctx, const DialogueRuntime& runtime);
} // namespace gts::dialogue
