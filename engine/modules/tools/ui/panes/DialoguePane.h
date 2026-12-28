#pragma once

#include <string>
#include <vector>

#include "DialogueCanvas.h"
#include "DialogueInspector.h"
#include "DialoguePreviewPanel.h"
#include "UiTextFieldWidget.h"
#include "ToolPaneBase.h"

namespace gts::tools
{
    class DialoguePane final : public ToolPaneBase
    {
        public:
        explicit DialoguePane(DialogueEditorSession& editor);
        void build(gts::ui::UiWidgetContext& context,
                   UiHandle                  parent,
                   BitmapFont*               font,
                   const UiLayoutSpec&       layout) override;
        void update(gts::ui::UiWidgetContext& context,
                    const ToolShellView&      view,
                    const UiLayoutSpec&       layout,
                    bool                      visible) override;
        void onEvent(gts::ui::UiWidgetContext& context,
                     UiEvent&                  event,
                     ToolCommandQueue&         commands,
                     const ToolShellView&      view) override;
        void destroy(gts::ui::UiWidgetContext& context) override;

        private:
        DialogueEditorSession&     editor;
        ToolListSection            files;
        ToolListSection            outline;
        gts::ui::UiLabelWidget     title, hint, message;
        gts::ui::UiButtonWidget    fit, start, arrange;
        gts::ui::UiButtonWidget    add, undo, redo, reload, save, inspect;
        gts::ui::UiTextFieldWidget search;
        DialogueInspector          inspector;
        std::string                query;
        std::vector<std::string>   results;
        bool                       refreshOutline = true;
        bool                       inspecting     = true;
        bool                       confirmReload  = false;
        bool                       displayedDirty = false;
        bool                       saved          = false;
        UiHandle                   rail           = UI_INVALID_HANDLE;
        DialoguePreview            preview;
        DialoguePreviewPanel       playback;
        gts::ui::UiButtonWidget    previewButton, restart, playtest;
        bool                       confirmPlaytest = false;
        glm::vec2                  editPan{};
        float                      editZoom = 1;
        void                       stopPreview();
        DialogueCanvas             canvas;
        std::vector<std::string>   displayedFiles;
        std::string                displayedFile, displayedNode;
    };
} // namespace gts::tools
