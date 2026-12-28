#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "DialogueEditorSession.h"
#include "DialoguePreview.h"
#include "UiTypes.h"
#include "UiWidget.h"

namespace gts::tools
{
    class DialogueCanvas final : public ui::UiWidget
    {
        public:
        DialogueCanvas(DialogueEditorSession& editor, const DialoguePreview& preview);
        void build(ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font);
        void sync(ui::UiWidgetContext& context, const UiLayoutSpec& layout, glm::vec2 pixels);
        void onEvent(ui::UiWidgetContext& context, UiEvent& event) override;
        void cancel();
        bool linking() const;

        private:
        enum class Drag
        {
            None,
            Pan,
            Move,
            Link
        };
        struct Card : ui::UiWidget
        {
            Card(ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font);
            void sync(ui::UiWidgetContext&          context,
                      const DialogueDraft&          draft,
                      const DialogueToolCatalog&    catalog,
                      const dialogue::DialogueNode& node,
                      const DialoguePreview&        preview,
                      UiColor                       accent,
                      bool                          destination);

            UiHandle addShape(ui::UiWidgetContext& context, UiNodeType type);

            struct RowWidgets
            {
                UiHandle background, caption, detail, badge, port;
            };
            BitmapFont*             font;
            UiHandle                stripe, speaker, identifier, body, input;
            std::vector<RowWidgets> outputs;
        };

        DialogueEditorSession& editor;
        const DialoguePreview& preview;
        std::string            centered;
        BitmapFont*            font = nullptr;
        glm::vec2              size{};
        Drag                   drag = Drag::None;
        glm::vec2              press{}, pointer{};
        std::size_t            output = 0;
        std::string            destination;
        UiHandle               strokes = UI_INVALID_HANDLE;
        std::vector<UiHandle>  lines;
        std::vector<Card>      cards;
        std::string            file;
        bool                   redraw = true;
        std::string            hit(const DialogueDraft& draft, glm::vec2 point) const;
        glm::vec2              position(const DialogueDraft& draft, const std::string& id) const;
    };
} // namespace gts::tools
