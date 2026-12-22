#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "UiWidget.h"

namespace gts::ui
{
    class UiTextFieldWidget : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, UiButtonDesc desc);
        void sync(UiWidgetContext& context, std::string_view value);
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

        UiButtonWidget     control;
        UiHandle           marker = UI_INVALID_HANDLE;
        const BitmapFont*  font   = nullptr;
        std::string        placeholder;
        std::string        draft;
        std::string        original;
        std::vector<float> caretOffsets;
        size_t             anchor  = 0;
        size_t             caret   = 0;
        bool               active  = false;
        bool               changed = false;
    };
} // namespace gts::ui
