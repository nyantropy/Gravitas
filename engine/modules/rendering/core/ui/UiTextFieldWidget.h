#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "UiWidget.h"
#include "UiNode.h"

namespace gts::ui
{
    struct UiTextFieldStyle
    {
        UiRectData background;
        UiColor    hoverFill;
        UiColor    editingFill;
        UiColor    focusBorder;
        UiColor    invalidBorder;
        float      focusWidth = 0.0f;
    };

    enum class UiTextFieldMode
    {
        SingleLine,
        Multiline
    };

    class UiTextFieldWidget : public UiWidget
    {
        public:
        void build(UiWidgetContext& context,
                   UiHandle         parent,
                   UiButtonDesc     desc,
                   UiTextFieldMode  mode = UiTextFieldMode::SingleLine);
        void sync(UiWidgetContext& context, std::string_view value);
        void applyStyle(UiWidgetContext& context, const UiTextFieldStyle& style, bool invalid = false) const;
        void beginEditing(UiWidgetContext& context);
        void onEvent(UiWidgetContext& context, UiEvent& event) override;
        void destroy(UiWidgetContext& context) override;

        bool               editing() const;
        bool               consumeTextChanged();
        const std::string& text() const;

        protected:
        virtual bool prepareInsertion(std::string& insertion) const;
        virtual bool submit();

        private:
        void replaceSelection(std::string insertion);

        struct Line
        {
            size_t             start;
            std::vector<float> offsets;
        };
        void   layoutLines(const std::string& text, float width, float scale, float spacing);
        size_t nearestCaret(size_t line, float x) const;
        size_t caretLine() const;

        std::vector<Line>     lines;
        std::string           measuredText;
        float                 measuredWidth = 0, measuredScale = 0, measuredSpacing = 0;
        std::vector<UiHandle> markers;
        bool                  multiline    = false;
        float                 lineHeight   = 0;
        size_t                firstVisible = 0;
        UiButtonWidget        control;
        const BitmapFont*     font = nullptr;
        std::string           placeholder;
        std::string           draft;
        std::string           original;
        size_t                anchor  = 0;
        size_t                caret   = 0;
        bool                  active  = false;
        bool                  changed = false;
    };
} // namespace gts::ui
