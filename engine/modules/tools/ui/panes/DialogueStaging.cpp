#include "DialogueStaging.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>

#include "ToolPaneWidgets.h"
#include "VNPresentationProfile.h"
#include "UiSystem.h"

namespace gts::tools
{
    using vn::DialogueMode;

    bool DialogueStaging::active() const
    {
        return scroll.valid();
    }

    void DialogueStaging::open(ui::UiWidgetContext&       context,
                               UiHandle                   parent,
                               BitmapFont*                font,
                               const DialogueToolCatalog& catalog)
    {
        ui::UiScrollViewDesc viewport;
        viewport.layout          = toolui::rect(.04f, 0, .93f, 1);
        viewport.wheelStepPixels = 56;
        viewport.indicatorColor  = ToolTheme::mutedText;
        scroll.build(context, parent, viewport);
        ui::UiStackDesc column;
        column.layout                = toolui::rect(0, 0, .98f, 1);
        column.layout.stackGapPixels = 6;
        stack.build(context, scroll.root(), column);
        auto row                        = ui::fillLayout();
        row.constraints.preferredHeight = {UiLayoutUnit::Pixels, 34};
        const auto group                = [&](std::vector<UiHandle>& rows)
        {
            const auto root = context.ui.createNode(context.surface, UiNodeType::Container, stack.root());
            context.ui.setLayout(context.surface, root, row);
            ui::setWidgetState(context, root, true, true, false);
            rows.push_back(root);
            return root;
        };
        const auto field = [&](std::vector<UiHandle>& rows, const std::string& caption)
        {
            const auto        root = group(rows);
            ui::UiLabelWidget label;
            label.build(
                context,
                root,
                toolLabel(font, caption, toolui::rect(0, 0, .33f, 1), ToolTheme::mutedText, ToolTheme::smallTextScale));
            return root;
        };
        const auto dropdown = [&](std::vector<UiHandle>& rows, ui::UiDropdownWidget& menu, const std::string& caption)
        {
            menu.build(context, field(rows, caption), toolDropdown(font, caption, toolui::rect(.34f, 0, .66f, 1)));
        };
        const auto number = [&](std::vector<UiHandle>& rows, ui::UiNumberFieldWidget& input, const std::string& caption)
        {
            input.build(context,
                        field(rows, caption),
                        toolButton(font, caption, toolui::rect(.34f, 0, .66f, 1), ToolTheme::bodyTextScale));
        };
        const auto buttons =
            [&](ui::UiButtonWidget& first, const std::string& a, ui::UiButtonWidget& second, const std::string& b)
        {
            const auto root = group(stageRows);
            first.build(context, root, toolButton(font, a, toolui::rect(0, 0, .49f, 1), ToolTheme::buttonTextScale));
            second.build(
                context, root, toolButton(font, b, toolui::rect(.51f, 0, .49f, 1), ToolTheme::buttonTextScale));
        };
        back.build(context, stack.root(), toolButton(font, "< Back to node", row, ToolTheme::buttonTextScale));
        title.build(context, stack.root(), toolLabel(font, "", row, ToolTheme::focus, ToolTheme::headerTextScale));
        mode.build(context, stack.root(), toolDropdown(font, "Conversation", row));
        auto help                              = row;
        help.constraints.preferredHeight.value = 46;
        hint.build(context, stack.root(), toolLabel(font, "", help, ToolTheme::mutedText, ToolTheme::smallTextScale));
        dropdown(interactiveRows, overrideMode, "This node");
        number(interactiveRows, fade, "Fade (s)");
        stageTitle.build(context, stack.root(), toolLabel(font, "", row, ToolTheme::focus, ToolTheme::bodyTextScale));
        dropdown(stageRows, stage, "Stage");
        buttons(copyStage, "Copy stage", removeStage, "Delete stage");
        dropdown(stageRows, background, "Backdrop");
        buttons(add, "+ Character", remove, "Remove");
        dropdown(characterRows, character, "Character");
        dropdown(characterRows, image, "Image");
        number(characterRows, x, "Center X");
        number(characterRows, y, "Center Y");
        number(characterRows, width, "Width");
        number(characterRows, height, "Height");
        cueTitle.build(context,
                       stack.root(),
                       toolLabel(font, "On entering this node", row, ToolTheme::focus, ToolTheme::bodyTextScale));
        dropdown(characterRows, target, "Animate");
        number(characterRows, appear, "Appear (s)");
        number(characterRows, shake, "Shake (s)");
        number(characterRows, amplitude, "Amplitude");
        number(characterRows, frequency, "Rate (Hz)");

        for (const auto& image : catalog.images)
            paths.push_back(image.id);
        backgrounds.push_back({0, "Solid black"});
        for (std::uint32_t i = 0; i < paths.size(); ++i)
        {
            const auto& label = catalog.images[i].displayName;
            images.push_back({i, label});
            backgrounds.push_back({i + 1, label});
        }
    }

    void DialogueStaging::sync(ui::UiWidgetContext& context, const DialogueDraft& draft)
    {
        const auto& presentation = draft.presentation;
        const auto& cue          = presentation.cue(draft.selection);
        const auto& layout       = presentation.stages.at(cue.stage);
        const auto& portraits    = layout.portraits;
        const bool  ambient      = presentation.mode == DialogueMode::Ambient;
        const bool  novel        = cue.mode.value_or(presentation.mode) == DialogueMode::VisualNovel;
        const bool  populated    = novel && !portraits.empty();
        for (auto handle : interactiveRows)
            ui::setWidgetState(context, handle, !ambient, !ambient, false);
        for (auto handle : stageRows)
            ui::setWidgetState(context, handle, novel, novel, false);
        for (auto handle : characterRows)
            ui::setWidgetState(context, handle, populated, populated, false);
        stageTitle.setVisible(context, novel);
        cueTitle.setVisible(context, populated);

        title.setText(context, "Presentation  /  " + draft.selection);
        syncToolButton(context, back, true, "< Back to node", true, false);
        const auto                        conflict = presentation.ambientConflict(draft.document.graph);
        std::vector<ui::UiDropdownOption> options{{0, "Conversation   /   World"},
                                                  {1, "Conversation   /   Visual novel"}};
        if (conflict.empty())
            options.push_back({2, "Conversation   /   Ambient"});
        mode.sync(context, options, static_cast<std::uint32_t>(presentation.mode));
        if (ambient)
        {
            hint.setText(context, "Timed speech over the scene. Gameplay continues.");
            return;
        }
        hint.setText(context, conflict.empty() ? "Fade through black on entry. Use 0 for a cut." : conflict);
        overrideMode.sync(context,
                          {{0, "Inherit"}, {1, "World"}, {2, "Visual novel"}},
                          cue.mode ? static_cast<std::uint32_t>(*cue.mode) + 1 : 0);
        const auto number = [&](ui::UiNumberFieldWidget& input, float value, float low, float high)
        {
            input.sync(context, value, low, high);
            styleToolField(context, input, input.invalid());
        };
        number(fade, cue.fadeSeconds, 0, 10);
        if (!novel)
            return;

        int uses = 0;
        for (const auto& [id, node] : draft.document.graph.nodes)
            if (presentation.cue(id).stage == cue.stage)
                ++uses;
        stageTitle.setText(context,
                           uses == 1 ? "Stage for this node" : "Stage shared by " + std::to_string(uses) + " nodes");
        options = {{0, "Default"}};
        for (std::uint32_t i = 1; i < presentation.stages.size(); ++i)
            options.push_back({i, "Stage " + std::to_string(i)});
        stage.sync(context, options, cue.stage);
        syncToolButton(context, copyStage, true, "Copy stage", true, false, ToolButtonStyle::Add);
        syncToolButton(context,
                       removeStage,
                       true,
                       "Delete stage",
                       cue.stage != 0 && uses == 1,
                       false,
                       ToolButtonStyle::Action,
                       true);
        const auto imageIndex = [&](const std::string& path)
        {
            return static_cast<std::uint32_t>(std::ranges::find(paths, path) - paths.begin());
        };
        background.sync(context, backgrounds, layout.background.empty() ? 0 : imageIndex(layout.background) + 1);
        syncToolButton(context,
                       add,
                       true,
                       "+ Character",
                       !images.empty() && portraits.size() < vn::VNInteractionLayout{}.maxSprites,
                       false,
                       ToolButtonStyle::Add);
        syncToolButton(context, remove, true, "Remove", populated, false, ToolButtonStyle::Delete);
        if (!populated)
            return;
        selected = std::min(selected, portraits.size() - 1);
        options.clear();
        for (std::uint32_t i = 0; i < portraits.size(); ++i)
            options.push_back(
                {i, std::to_string(i + 1) + "  " + std::filesystem::path(portraits[i].image).stem().string()});
        character.sync(context, options, selected);
        target.sync(context, options, cue.portrait);
        const auto& portrait = portraits[selected];
        image.sync(context, images, imageIndex(portrait.image));
        number(x, portrait.position.x, 0, 1);
        number(y, portrait.position.y, 0, 1);
        number(width, portrait.size.x, .01f, 2);
        number(height, portrait.size.y, .01f, 2);
        number(appear, cue.appearSeconds, 0, 10);
        number(shake, cue.shakeSeconds, 0, 10);
        number(amplitude, cue.amplitude, 0, .2f);
        number(frequency, cue.frequency, 1, 60);
    }

    bool DialogueStaging::edit(ui::UiWidgetContext& context, UiEvent& event, DialogueDraft& draft)
    {
        scroll.onEvent(context, event);
        if (event.consumed)
            return false;
        back.onEvent(context, event);
        if (back.consumePressed())
        {
            close(context);
            return false;
        }
        for (auto* menu : {&mode, &overrideMode, &stage, &background, &character, &image, &target})
            menu->onEvent(context, event);
        for (auto* button : {&copyStage, &removeStage, &add, &remove})
            button->onEvent(context, event);
        auto&       presentation = draft.presentation;
        const auto& id           = draft.selection;
        auto        cue          = presentation.cue(id);
        auto&       layout       = presentation.stages.at(cue.stage);
        auto&       portraits    = layout.portraits;
        if (const auto index = character.consumeSelection())
        {
            selected = *index;
            return false;
        }
        if (const auto choice = mode.consumeSelection())
        {
            draft.checkpoint();
            presentation.mode = static_cast<DialogueMode>(*choice);
            return true;
        }
        if (const auto choice = overrideMode.consumeSelection())
        {
            draft.checkpoint();
            cue.mode.reset();
            if (*choice)
                cue.mode = static_cast<DialogueMode>(*choice - 1);
        }
        else if (const auto index = stage.consumeSelection())
        {
            draft.checkpoint();
            cue.stage = *index;
            selected = cue.portrait = 0;
            cue.appearSeconds = cue.shakeSeconds = 0;
        }
        else if (copyStage.consumePressed())
        {
            draft.checkpoint();
            cue.stage = static_cast<int>(presentation.stages.size());
            presentation.stages.push_back(layout);
        }
        else if (removeStage.consumePressed())
        {
            draft.checkpoint();
            presentation.stages.erase(presentation.stages.begin() + cue.stage);
            for (auto& [node, other] : presentation.nodes)
                if (other.stage > cue.stage)
                    --other.stage;
            cue.stage = cue.portrait = 0;
            cue.appearSeconds = cue.shakeSeconds = 0;
        }
        else if (const auto index = background.consumeSelection())
        {
            draft.checkpoint();
            layout.background = *index ? paths.at(*index - 1) : "";
        }
        else if (add.consumePressed())
        {
            draft.checkpoint();
            selected = portraits.size();
            portraits.push_back({paths.front()});
        }
        else if (remove.consumePressed())
        {
            draft.checkpoint();
            portraits.erase(portraits.begin() + selected);
            for (auto& [node, other] : presentation.nodes)
            {
                if (other.stage != cue.stage)
                    continue;
                if (other.portrait == static_cast<int>(selected))
                {
                    other.portrait      = 0;
                    other.appearSeconds = other.shakeSeconds = 0;
                }
                else if (other.portrait > static_cast<int>(selected))
                    --other.portrait;
            }
            return true;
        }
        else if (const auto index = image.consumeSelection())
        {
            draft.checkpoint();
            portraits.at(selected).image = paths.at(*index);
        }
        else if (const auto index = target.consumeSelection())
        {
            draft.checkpoint();
            cue.portrait = *index;
        }
        else
        {
            const auto commit = [&](ui::UiNumberFieldWidget& input, float& value)
            {
                if (!input.contains(event))
                    return false;
                input.onEvent(context, event);
                const auto changed = input.consumeCommittedValue();
                if (!changed || *changed == value)
                    return false;
                draft.checkpoint();
                value = *changed;
                return true;
            };
            if (selected < portraits.size())
            {
                auto& portrait = portraits[selected];
                if (commit(x, portrait.position.x) || commit(y, portrait.position.y) ||
                    commit(width, portrait.size.x) || commit(height, portrait.size.y))
                    return true;
            }
            if (!commit(fade, cue.fadeSeconds) && !commit(appear, cue.appearSeconds) &&
                !commit(shake, cue.shakeSeconds) && !commit(amplitude, cue.amplitude) &&
                !commit(frequency, cue.frequency))
                return false;
        }
        presentation.nodes[id] = cue;
        return true;
    }

    void DialogueStaging::close(ui::UiWidgetContext& context)
    {
        if (!active())
            return;
        for (auto* menu : {&mode, &overrideMode, &stage, &background, &character, &image, &target})
            menu->destroy(context);
        scroll.destroy(context);
        *this = {};
    }
} // namespace gts::tools
