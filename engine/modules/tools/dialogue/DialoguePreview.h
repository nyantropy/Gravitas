#pragma once

#include "DialoguePlayback.h"
#include "UiComposition.h"
#include "UiWidget.h"
#include "VNDialogueView.h"

namespace gts::tools
{
    struct DialogueDraft;

    class DialoguePreview final : public UiComposition
    {
        public:
        DialoguePreview(UiSystem&              ui,
                        UiSurfaceId            surface,
                        const DialogueDraft&   draft,
                        BitmapFont&            font,
                        vn::VNDialogueUiConfig config);
        void build(UiCompositionContext& context) override;
        void update(UiCompositionContext& context) override;
        void onEvent(UiCompositionContext& context, UiEvent& event) override;
        bool tick(UiSystem& ui, DialogueDraft& draft, float dt);

        private:
        BitmapFont&               font;
        dialogue::DialogueRuntime dialogue;
        vn::DialoguePlayback      playback;
        vn::VNRuntime             runtime;
        vn::VNDialogueView        view;
        ui::UiButtonWidget        stop, next;
        bool                      closing = false;
        bool                      advance = false;
    };
} // namespace gts::tools
