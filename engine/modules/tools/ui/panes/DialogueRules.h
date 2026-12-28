#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "DialogueEditorSession.h"
#include "UiDropdownWidget.h"
#include "UiTextFieldWidget.h"
#include "UiWidget.h"

namespace gts::tools
{
    class DialogueRules
    {
        public:
        enum class Group
        {
            Entry,
            Exit,
            Conditions,
            Actions,
            Setup
        };

        explicit DialogueRules(const DialogueToolCatalog& catalog);
        void open(ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font, Group group, std::size_t choice = 0);
        bool active() const;
        void
        sync(ui::UiWidgetContext& context, const dialogue::DialogueGraph& graph, const dialogue::DialogueNode& node);
        bool edit(ui::UiWidgetContext& context, UiEvent& event, DialogueDraft& draft);
        void syncSetup(ui::UiWidgetContext& context, const std::vector<dialogue::DialogueAction>& actions);
        bool editSetup(ui::UiWidgetContext& context, UiEvent& event, std::vector<dialogue::DialogueAction>& actions);
        void close(ui::UiWidgetContext& context);

        private:
        struct Field
        {
            ui::UiLabelWidget     label;
            ui::UiTextFieldWidget text;
            ui::UiDropdownWidget  dropdown;
        };

        struct Row
        {
            Row(ui::UiWidgetContext&     context,
                UiHandle                 parent,
                BitmapFont*              font,
                const std::string&       id,
                const DialogueOperation* spec);
            UiHandle           root;
            std::string        id;
            ui::UiLabelWidget  title, description;
            ui::UiButtonWidget up, down, remove;
            std::vector<Field> fields;
        };

        const DialogueToolCatalog& catalog;
        BitmapFont*                font   = nullptr;
        Group                      group  = Group::Entry;
        std::size_t                choice = 0;
        ui::UiScrollViewWidget     scroll;
        ui::UiStackWidget          stack;
        ui::UiButtonWidget         back;
        ui::UiLabelWidget          heading, hint;
        ui::UiDropdownWidget       add;
        std::vector<Row>           rows;
        bool                       reveal = false;

        template <class Item>
        void syncList(ui::UiWidgetContext& context, const std::vector<Item>& items, bool allowHandoff);
        template <class Item>
        bool editList(ui::UiWidgetContext& context, UiEvent& event, std::vector<Item>& items, DialogueDraft* draft);
        void clearRows(ui::UiWidgetContext& context);
    };
} // namespace gts::tools
