#include "CreateResourceDialog.h"
#include "ToolCommand.h"
#include "GtsKey.h"
#include "GtsPaths.h"
#include "UiModalManager.h"
#include "ToolTheme.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <stdexcept>

namespace gts::tools
{
    namespace
    {
        constexpr std::array                         roots{"prefabs", "scenes", "particles", "materials"};
        const std::vector<gts::ui::UiDropdownOption> kinds{
            {0, "Prefab"}, {1, "Scene"}, {2, "Particle effect"}, {3, "Material"}, {4, "New folder"}};
    } // namespace

    void CreateResourceDialog::open(gts::ui::UiWidgetContext&                     context,
                                    BitmapFont*                                   font,
                                    const std::string&                            folder,
                                    bool                                          offerModel,
                                    CreatePurpose                                 purpose,
                                    const std::vector<gts::ui::UiDropdownOption>& preview)
    {
        if (modal != UI_INVALID_MODAL)
            return;
        target               = {};
        const auto requested = std::filesystem::path(folder);
        if (!requested.empty())
            for (size_t i = 0; i < roots.size(); ++i)
                if (*requested.begin() == roots[i])
                {
                    target.folder = requested;
                    target.type   = static_cast<ResourceType>(i);
                }
        target.purpose = purpose;
        if (purpose == CreatePurpose::AttachEffect)
        {
            target.type   = ResourceType::Effect;
            target.folder = "particles";
        }
        if (purpose == CreatePurpose::CopyMaterial || purpose == CreatePurpose::AssignMaterial)
        {
            target.type   = ResourceType::Material;
            target.folder = "materials";
        }
        customId = false;
        pivots   = preview;
        pivot    = pivots.empty() ? 0 : pivots.front().value;
        useModel = purpose == CreatePurpose::Extract;
        if (useModel || purpose == CreatePurpose::Unique || purpose == CreatePurpose::CopyPrefab)
        {
            target.type   = ResourceType::Prefab;
            target.folder = "prefabs";
        }
        if (purpose == CreatePurpose::CopyScene)
        {
            target.type   = ResourceType::Scene;
            target.folder = "scenes";
        }
        overlay = context.ui.createNode(context.surface, UiNodeType::Rect, context.compositionRoot);
        context.ui.setLayout(context.surface, overlay, gts::ui::fillLayout());
        toolui::setRectPayload(context.ui, context.surface, overlay, {0, 0, 0, 0.48f});
        gts::ui::setWidgetState(context, overlay, true, true, true);
        const auto panel                    = context.ui.createNode(context.surface, UiNodeType::Rect, overlay);
        auto       box                      = gts::ui::fillLayout();
        box.constraints.horizontalAlignment = UiLayoutAlignment::Center;
        box.constraints.verticalAlignment   = UiLayoutAlignment::Center;
        box.constraints.preferredWidth      = {UiLayoutUnit::Pixels, 540};
        box.constraints.preferredHeight     = {UiLayoutUnit::Pixels, 390};
        context.ui.setLayout(context.surface, panel, box);
        toolui::setSurfacePayload(context.ui, context.surface, panel, toolui::SurfaceRole::Overlay);
        gts::ui::setWidgetState(context, panel, true, true, true);

        gts::ui::UiLabelWidget title;
        title.build(context,
                    panel,
                    toolLabel(font,
                              purpose == CreatePurpose::Unique    ? "Make placement unique"
                              : purpose == CreatePurpose::Extract ? "Save selection as prefab"
                                                                  : "Create in Project",
                              toolui::rect(.05f, .015f, .9f, .11f),
                              ToolTheme::text,
                              ToolTheme::headerTextScale));
        kind.build(context, panel, toolDropdown(font, "Type", toolui::rect(.05f, .13f, .90f, .11f)));
        name.build(context,
                   panel,
                   toolButton(font, "Display name", toolui::rect(.05f, .27f, .90f, .11f), ToolTheme::bodyTextScale));
        id.build(
            context, panel, toolButton(font, "ID", toolui::rect(.05f, .41f, .90f, .11f), ToolTheme::bodyTextScale));
        folders.build(context, panel, toolDropdown(font, "Folder", toolui::rect(.05f, .55f, .90f, .11f)));
        path.build(
            context,
            panel,
            toolLabel(font, "", toolui::rect(.05f, .675f, .90f, .13f), ToolTheme::mutedText, ToolTheme::bodyTextScale));
        cancel.build(context,
                     panel,
                     toolButton(font, "Cancel", toolui::rect(.4f, .84f, .25f, .11f), ToolTheme::buttonTextScale));
        accept.build(context,
                     panel,
                     toolButton(font, "Create", toolui::rect(.7f, .84f, .25f, .11f), ToolTheme::buttonTextScale));
        if (offerModel || purpose == CreatePurpose::Extract)
            fromModel.build(
                context,
                panel,
                toolButton(font, "From model", toolui::rect(.05f, .84f, .30f, .11f), ToolTheme::buttonTextScale));
        UiModalDesc dialog;
        dialog.owner           = overlay;
        dialog.initialFocus    = name.root();
        dialog.dismissOnCancel = false;
        modal                  = context.ui.pushModal(context.surface, dialog);
        name.beginEditing(context);
    }

    void CreateResourceDialog::sync(gts::ui::UiWidgetContext& context)
    {
        if (modal == UI_INVALID_MODAL)
            return;
        namespace fs    = std::filesystem;
        const auto root = GtsPaths::getProjectRoot() / "resources";
        const auto type = static_cast<uint32_t>(target.type);
        if (choices.empty())
        {
            for (size_t i = 0; i < roots.size(); ++i)
            {
                if (type != i && target.type != ResourceType::Folder)
                    continue;
                choices.push_back({static_cast<uint32_t>(choices.size()), roots[i]});
                std::error_code                  error;
                fs::recursive_directory_iterator it(root / roots[i], error);
                while (!error && it != fs::recursive_directory_iterator{})
                {
                    if (it->is_directory(error) && !it->is_symlink(error))
                        choices.push_back({static_cast<uint32_t>(choices.size()),
                                           it->path().lexically_relative(root).generic_string()});
                    it.increment(error);
                }
            }
        }
        const auto choice =
            std::ranges::find(choices, target.folder.generic_string(), &gts::ui::UiDropdownOption::label);
        const auto index = choice == choices.end() ? 0 : choice->value;
        target.folder    = choices[index].label;
        if (target.purpose == CreatePurpose::Extract)
            kind.sync(context, pivots, pivot);
        else if (target.purpose == CreatePurpose::Standalone)
            kind.sync(context, kinds, type);
        else
            kind.sync(context, std::vector<gts::ui::UiDropdownOption>{kinds.at(type)}, type);
        folders.sync(context, choices, index);
        name.sync(context, target.name);
        id.sync(context, target.id);
        styleToolField(context, name);
        styleToolField(context, id);
        try
        {
            path.setText(context, target.destination().lexically_relative(root).generic_string());
            valid = true;
        }
        catch (const std::exception& failure)
        {
            path.setText(context, failure.what());
            valid = false;
        }
        if (fromModel.valid())
            syncToolButton(context,
                           fromModel,
                           target.type == ResourceType::Prefab,
                           target.purpose == CreatePurpose::Extract ? "Replace" : "From model",
                           true,
                           useModel);
        syncToolButton(context, accept, true, "Create", valid, valid);
        syncToolButton(context, cancel, true, "Cancel", true, false);
    }

    bool CreateResourceDialog::onEvent(gts::ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue& commands)
    {
        if (modal == UI_INVALID_MODAL)
            return false;
        if (event.consumed || event.phase != UiEventPhase::Target)
            return true;
        if (fromModel.valid())
        {
            fromModel.onEvent(context, event);
            if (fromModel.consumePressed())
                useModel = !useModel;
        }
        kind.onEvent(context, event);
        folders.onEvent(context, event);
        name.onEvent(context, event);
        id.onEvent(context, event);
        accept.onEvent(context, event);
        cancel.onEvent(context, event);
        if (auto selected = kind.consumeSelection())
        {
            if (target.purpose == CreatePurpose::Extract)
                pivot = *selected;
            else
                target.type = static_cast<ResourceType>(*selected);
            choices.clear();
        }
        if (auto selected = folders.consumeSelection(); selected && *selected < choices.size())
            target.folder = choices[*selected].label;
        if (id.consumeTextChanged())
        {
            customId  = true;
            target.id = id.text();
        }
        if (name.consumeTextChanged())
        {
            target.name = name.text();
            if (!customId)
            {
                target.id = target.name;
                std::ranges::replace(target.id, ' ', '_');
            }
        }
        if (cancel.consumePressed() || event.type == UiEventType::NavigationCancel ||
            (event.type == UiEventType::KeyDown && static_cast<GtsKey>(event.keyCode) == GtsKey::Escape))
            close(context);
        else if (accept.consumePressed() && valid)
        {
            ToolCommand command(target.purpose == CreatePurpose::Extract || target.purpose == CreatePurpose::Unique
                                    ? ToolCommandType::SaveSelection
                                    : ToolCommandType::CreateResource);
            command.index     = pivot;
            command.target    = target;
            command.boolValue = useModel && target.type == ResourceType::Prefab;
            commands.push(std::move(command));
            close(context);
        }
        return true;
    }

    void CreateResourceDialog::close(gts::ui::UiWidgetContext& context)
    {
        if (modal == UI_INVALID_MODAL)
            return;
        context.ui.popModal(context.surface, modal);
        kind.destroy(context);
        folders.destroy(context);
        choices.clear();
        name.destroy(context);
        id.destroy(context);
        path.destroy(context);
        if (fromModel.valid())
            fromModel.destroy(context);
        accept.destroy(context);
        cancel.destroy(context);
        context.ui.removeNode(context.surface, overlay);
        modal   = UI_INVALID_MODAL;
        overlay = UI_INVALID_HANDLE;
    }
} // namespace gts::tools
