#include "Uuid.h"
#include "CreateResourceDialog.h"
#include "ToolCommand.h"
#include "GtsKey.h"
#include "GtsPaths.h"
#include "AssetCatalog.h"
#include "UiModalManager.h"
#include "ToolTheme.h"
#include <algorithm>
#include <array>
#include <utility>
#include <filesystem>
#include <stdexcept>

namespace gts::tools
{
    namespace
    {
        constexpr std::array roots{std::pair{ResourceType::Prefab, "prefabs"},
                                   std::pair{ResourceType::Effect, "particles"},
                                   std::pair{ResourceType::Material, "materials"},
                                   std::pair{ResourceType::Texture, "textures"}};
        constexpr std::array titles{"New prefab",
                                    "New particle effect",
                                    "New material",
                                    "New folder",
                                    "Import model (.glb)",
                                    "Import texture (.png / .jpg)"};
    } // namespace

    void CreateResourceDialog::open(gts::ui::UiWidgetContext&                     context,
                                    BitmapFont*                                   font,
                                    const std::string&                            folder,
                                    bool                                          offerModel,
                                    CreatePurpose                                 purpose,
                                    const std::vector<gts::ui::UiDropdownOption>& preview,
                                    ResourceType                                  type)
    {
        if (modal != UI_INVALID_MODAL)
            return;
        target         = {};
        sourceFolder   = GtsPaths::getProjectRoot();
        target.folder  = folder;
        target.purpose = purpose;
        switch (purpose)
        {
        case CreatePurpose::Standalone:
        case CreatePurpose::Reimport:
            target.type = type;
            break;
        case CreatePurpose::AttachEffect:
            target.type = ResourceType::Effect;
            break;
        case CreatePurpose::CopyMaterial:
        case CreatePurpose::AssignMaterial:
            target.type = ResourceType::Material;
            break;
        default:
            target.type = ResourceType::Prefab;
            break;
        }
        if (target.type != ResourceType::Folder && purpose != CreatePurpose::Reimport)
            target.id = Uuid::generate();
        pivots               = preview;
        pivot                = pivots.empty() ? 0 : pivots.front().value;
        useModel             = purpose == CreatePurpose::Extract;
        const bool importing = target.type == ResourceType::Texture || target.type == ResourceType::Model;
        overlay              = context.ui.createNode(context.surface, UiNodeType::Rect, context.compositionRoot);
        context.ui.setLayout(context.surface, overlay, gts::ui::fillLayout());
        toolui::setRectPayload(context.ui, context.surface, overlay, {0, 0, 0, 0.48f});
        gts::ui::setWidgetState(context, overlay, true, true, true);
        const auto panel                    = context.ui.createNode(context.surface, UiNodeType::Rect, overlay);
        auto       box                      = gts::ui::fillLayout();
        box.constraints.horizontalAlignment = UiLayoutAlignment::Center;
        box.constraints.verticalAlignment   = UiLayoutAlignment::Center;
        box.constraints.preferredWidth      = {UiLayoutUnit::Pixels, 540};
        box.constraints.preferredHeight     = {UiLayoutUnit::Pixels, importing ? 410.f : 322.f};
        context.ui.setLayout(context.surface, panel, box);
        toolui::setSurfacePayload(context.ui, context.surface, panel, toolui::SurfaceRole::Overlay);
        gts::ui::setWidgetState(context, panel, true, true, true);

        gts::ui::UiLabelWidget title;
        title.build(context,
                    panel,
                    toolLabel(font,
                              purpose == CreatePurpose::Reimport  ? "Replace source"
                              : purpose == CreatePurpose::Unique  ? "Make placement unique"
                              : purpose == CreatePurpose::Extract ? "Save selection as prefab"
                                                                  : titles.at(static_cast<size_t>(target.type)),
                              toolui::rect(.05f, .015f, .9f, .11f),
                              ToolTheme::text,
                              ToolTheme::headerTextScale));
        if (purpose == CreatePurpose::Extract ||
            (target.type == ResourceType::Texture && purpose != CreatePurpose::Reimport))
            kind.build(context,
                       panel,
                       toolDropdown(font,
                                    purpose == CreatePurpose::Extract ? "Pivot" : "Usage",
                                    toolui::rect(.05f, .12f, .90f, .09f)));
        files.build(context, panel, toolDropdown(font, "Source file", toolui::rect(.05f, .23f, .90f, .09f)));
        name.build(context,
                   panel,
                   toolButton(font,
                              "Display name",
                              toolui::rect(.05f, importing ? .35f : .27f, .90f, .105f),
                              ToolTheme::bodyTextScale));
        folders.build(context, panel, toolDropdown(font, "Folder", toolui::rect(.05f, .49f, .90f, .105f)));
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
        if ((offerModel && target.type == ResourceType::Prefab) || purpose == CreatePurpose::Extract)
            fromModel.build(
                context,
                panel,
                toolButton(font, "From model", toolui::rect(.05f, .84f, .30f, .11f), ToolTheme::buttonTextScale));
        UiModalDesc dialog;
        dialog.owner           = overlay;
        dialog.initialFocus    = importing ? files.root() : name.root();
        dialog.dismissOnCancel = false;
        modal                  = context.ui.pushModal(context.surface, dialog);
        if (!importing)
            name.beginEditing(context);
    }

    void CreateResourceDialog::sync(gts::ui::UiWidgetContext& context)
    {
        if (modal == UI_INVALID_MODAL)
            return;
        namespace fs    = std::filesystem;
        const auto root = GtsPaths::getProjectRoot() / "resources";

        const bool model     = target.type == ResourceType::Model;
        const bool importing = model || target.type == ResourceType::Texture;
        const bool reimport  = target.purpose == CreatePurpose::Reimport;
        if (importing && sources.empty())
        {
            paths   = {sourceFolder, sourceFolder.parent_path()};
            sources = {{0, "Browse " + sourceFolder.filename().string() + "..."}, {1, "..   Parent folder"}};
            std::error_code        error;
            fs::directory_iterator it(sourceFolder, error);
            while (!error && it != fs::directory_iterator{})
            {
                const auto file = it->path();
                const auto ext  = file.extension();
                if ((it->is_directory(error) && !file.filename().string().starts_with(".")) ||
                    (it->is_regular_file(error) &&
                     (model ? ext == ".glb" : ext == ".png" || ext == ".jpg" || ext == ".jpeg")))
                    paths.push_back(file);
                it.increment(error);
            }
            std::sort(paths.begin() + 2, paths.end());
            for (size_t i = 2; i < paths.size(); ++i)
                sources.push_back({static_cast<uint32_t>(i),
                                   paths[i].filename().string() + (fs::is_directory(paths[i], error) ? "/" : "")});
        }
        if (importing)
        {
            const auto selected = std::ranges::find(paths, target.source);
            files.sync(context, sources, selected == paths.end() ? 0 : static_cast<uint32_t>(selected - paths.begin()));
        }
        gts::ui::setWidgetState(context, files.root(), importing, importing, importing);
        for (auto control : {folders.root(), name.root()})
            gts::ui::setWidgetState(context, control, !reimport, !reimport, !reimport);
        if (choices.empty() && model)
        {
            std::error_code                  error;
            fs::recursive_directory_iterator it(root / "assets", error);
            while (!error && it != fs::recursive_directory_iterator{})
            {
                if (it->is_directory(error) && !it->is_symlink(error))
                {
                    if (fs::exists(it->path() / "asset.json"))
                        it.disable_recursion_pending();
                    else
                        choices.push_back({static_cast<uint32_t>(choices.size()),
                                           it->path().lexically_relative(root).generic_string()});
                }
                it.increment(error);
            }
            if (choices.empty())
                choices.push_back({0, "assets/models"});
        }
        if (choices.empty())
        {
            for (const auto& [type, category] : roots)
            {
                if (target.type != ResourceType::Folder && target.type != type)
                    continue;
                choices.push_back({static_cast<uint32_t>(choices.size()), category});
                std::error_code                  error;
                fs::recursive_directory_iterator it(root / category, error);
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
        else if (kind.valid())
        {
            std::vector<gts::ui::UiDropdownOption> roles;
            for (const auto role : assets::textureRoles)
                roles.push_back({static_cast<uint32_t>(roles.size()), std::string("Usage  /  ") + role});
            kind.sync(context, roles, pivot);
        }
        folders.sync(context, choices, index);
        name.sync(context, target.name);
        styleToolField(context, name);
        try
        {
            if (importing && target.source.empty())
                throw std::runtime_error("Choose a source in " + sourceFolder.string());
            path.setText(context,
                         reimport ? "Reimport into the selected model, keeping its ID"
                                  : target.destination().lexically_relative(root).generic_string());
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
        syncToolButton(context,
                       accept,
                       true,
                       reimport    ? "Reimport"
                       : importing ? "Import"
                                   : "Create",
                       valid,
                       false,
                       reimport ? ToolButtonStyle::Change : ToolButtonStyle::Add);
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
        if (target.type == ResourceType::Model || target.type == ResourceType::Texture)
        {
            files.onEvent(context, event);
            if (auto selection = files.consumeSelection(); selection && *selection && *selection < paths.size())
            {
                const auto&     file = paths[*selection];
                std::error_code error;
                if (std::filesystem::is_directory(file, error))
                {
                    sourceFolder = file;
                    sources.clear();
                    target.source.clear();
                }
                else
                {
                    target.source = file;
                    target.name   = file.stem().string();
                }
            }
        }
        if (kind.valid())
            kind.onEvent(context, event);
        folders.onEvent(context, event);
        name.onEvent(context, event);
        accept.onEvent(context, event);
        cancel.onEvent(context, event);
        if (auto selected = kind.consumeSelection(); kind.valid() && selected)
        {
            pivot = *selected;
            if (target.type == ResourceType::Texture)
                target.textureRole = assets::textureRoles.at(*selected);
        }
        if (auto selected = folders.consumeSelection(); selected && *selected < choices.size())
            target.folder = choices[*selected].label;
        if (name.consumeTextChanged())
            target.name = name.text();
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
        files.destroy(context);
        sources.clear();
        paths.clear();
        if (kind.valid())
            kind.destroy(context);
        folders.destroy(context);
        choices.clear();
        name.destroy(context);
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
