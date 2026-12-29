#include "AppearanceInspector.h"

#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include "AssetBrowserSession.h"
#include "AssetPreviewWorld.h"
#include "ToolPropertyTypes.h"

namespace gts::tools
{
    ToolPropertyDescriptor appearanceSelector(const assets::AssetAppearances& choices, const std::string& selected)
    {
        ToolPropertyDescriptor row;
        row.id          = "appearance";
        row.displayName = "Variant";
        row.kind        = ToolPropertyKind::Enum;
        row.enumValues.push_back({0, "Default"});
        for (const auto& item : choices.variants)
        {
            const auto index = static_cast<uint32_t>(row.enumValues.size());
            if (item.name == selected)
                row.uintValue = index;
            row.enumValues.push_back({index, item.name});
        }
        if (!selected.empty() && !row.uintValue)
        {
            row.uintValue = static_cast<uint32_t>(row.enumValues.size());
            row.enumValues.push_back({row.uintValue, "Missing: " + selected});
        }
        return row;
    }

    ToolPropertySection describeAppearance(const AssetBrowserEntry& asset, const AssetPreviewPlayback& playback)
    {
        ToolPropertySection section;
        section.title       = "Materials & meshes";
        section.collapseKey = "asset.appearance";
        section.labelWidth  = 0.34f;
        auto&       rows    = section.properties;
        const auto& layer   = asset.selectedAppearance();
        const auto  selector =
            [&](const char* id, const char* label, ToolCommandType type, uint32_t selected) -> ToolPropertyDescriptor&
        {
            auto& row        = rows.emplace_back();
            row.id           = id;
            row.displayName  = label;
            row.kind         = ToolPropertyKind::Enum;
            row.command.type = type;
            row.uintValue    = selected;
            return row;
        };
        const auto color = [&](const char*                                id,
                               const char*                                label,
                               ToolCommandType                            type,
                               std::optional<assets::MaterialColorSource> selected,
                               const char*                                inherited)
        {
            auto& row      = selector(id, label, type, selected ? static_cast<uint32_t>(*selected) + 1 : 0);
            row.enabled    = asset.editable || type == ToolCommandType::PreviewColor;
            row.enumValues = {{0, inherited}, {1, "Combined"}, {2, "Solid"}, {3, "Vertex color"}, {4, "Texture"}};
        };
        auto& variant        = rows.emplace_back(appearanceSelector(asset.appearances(), layer.name));
        variant.command.type = ToolCommandType::SelectAppearance;
        color("asset.preview", "Preview", ToolCommandType::PreviewColor, asset.preview, "As authored");
        color("asset.color",
              "Base RGB",
              ToolCommandType::SetAppearanceColor,
              layer.colorSource,
              asset.variant ? "Inherit" : "Default (combined)");

        auto& material = selector("asset.material", "Material", ToolCommandType::SelectMaterial, asset.material);
        std::set<std::string> seen;
        for (uint32_t i = 0; i < playback.parts.size(); ++i)
        {
            const auto& name = playback.parts[i].material;
            if (seen.insert(name).second)
                material.enumValues.push_back({i, name.empty() ? "(unnamed)" : name});
        }
        const auto& target   = playback.parts[asset.material];
        const auto  override = std::ranges::find(layer.materials, target.material, &assets::MaterialColor::material);
        if (!target.material.empty())
        {
            color("asset.material.color",
                  "Color",
                  ToolCommandType::SetMaterialColor,
                  override == layer.materials.end() ? std::nullopt : std::optional(override->source),
                  "Inherit");
        }
        bool all = true, any = false, uv = true, painted = true;
        for (size_t i = 0; i < playback.parts.size(); ++i)
        {
            const auto& part = playback.parts[i];
            if (part.material != target.material)
                continue;
            all &= playback.styles[i].visible;
            any |= playback.styles[i].visible;
            uv &= part.uv0;
            painted &= part.vertexColor;
        }
        std::string inputs = painted ? "Paint" : "No paint";
        inputs += target.texture ? " / Texture" : " / No texture";
        inputs += uv ? " / UV0" : " / No UV";
        rows.push_back(readOnlyProperty("asset.inputs", "Inputs", inputs));
        if (target.material.empty())
            rows.push_back(readOnlyProperty("asset.unnamed", "Name", "Name material in source"));
        else
        {
            auto& group =
                rows.emplace_back(boolProperty("asset.group", any && !all ? "All (mixed)" : "All parts", all));
            group.enabled       = asset.editable;
            group.command       = ToolCommand(ToolCommandType::SetMaterialVisible);
            group.command.index = asset.material;
            seen.clear();
            for (size_t i = 0; i < playback.parts.size(); ++i)
            {
                const auto& part = playback.parts[i];
                if (part.material != target.material || part.node.empty() || !seen.insert(part.node).second)
                    continue;
                auto& row = rows.emplace_back(
                    boolProperty("asset.part." + std::to_string(i), part.node, playback.styles[i].visible));
                row.enabled       = asset.editable;
                row.command       = ToolCommand(ToolCommandType::SetPartVisible);
                row.command.index = i;
            }
        }
        if (!asset.editable)
            return section;

        const auto action = [&](const char* label, const char* button, ToolCommandType type) -> ToolPropertyDescriptor&
        {
            auto& row        = rows.emplace_back();
            row.id           = std::string("asset.action.") + button;
            row.displayName  = label;
            row.kind         = ToolPropertyKind::Action;
            row.textValue    = button;
            row.command.type = type;
            return row;
        };
        if (!layer.parts.empty())
            action("Visibility", "Reset", ToolCommandType::ResetVisibility);
        auto& add  = action("Variant", "New", ToolCommandType::NewAppearance);
        add.dialog = ToolCommandDialogDesc{"New appearance", "Starts with the asset defaults", "Name", "Create"};
        if (asset.variant)
        {
            auto& copy           = action("Variant", "Copy", ToolCommandType::DuplicateAppearance);
            copy.command.value   = layer.name + " copy";
            copy.dialog          = ToolCommandDialogDesc{"Duplicate appearance", layer.name, "Name", "Copy"};
            auto& rename         = action("Variant", "Rename", ToolCommandType::RenameAppearance);
            rename.command.value = layer.name;
            rename.dialog        = ToolCommandDialogDesc{
                "Rename appearance", "Update references in World after renaming", "Name", "Rename"};
            auto& remove  = action("Variant", "Delete", ToolCommandType::DeleteAppearance);
            remove.dialog = ToolCommandDialogDesc{"Delete appearance", layer.name, "", "Delete"};
        }
        return section;
    }
} // namespace gts::tools
