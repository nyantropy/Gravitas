#include "AssetBrowserSession.h"
#include "AssetManifestPaths.h"
#include "RuntimeAssetPolicy.h"
#include "ColliderInspector.h"
#include "GlmConfig.h"
#include "GtsPaths.h"
#include "ToolCommand.h"
#include "ToolStringUtils.h"
#include <algorithm>
#include <iterator>
#include <limits>
#include <map>
#include <stdexcept>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <variant>
namespace gts::tools
{
    std::string AssetBrowserEntry::key() const
    {
        if (prefab)
            return "prefab:" + prefab->id;
        return valid ? "model:" + manifest.id : manifestPath;
    }

    bool AssetBrowserEntry::canPlace() const
    {
        return valid && !sourceMissing && !history.dirty();
    }

    const AssetBrowserEntry::Draft* AssetBrowserEntry::draft() const
    {
        if (!history.dirty())
            return nullptr;
        if (const auto* applied = history.pending(false))
            return &applied->after;

        // Undoing back past the save point can leave every retained edit on the redo side.
        return &history.pending(true)->before;
    }

    const std::vector<physics::ColliderShape>& AssetBrowserEntry::colliders() const
    {
        const auto* current = draft();
        return current ? current->colliders : manifest.colliders;
    }

    const assets::AssetAppearances& AssetBrowserEntry::appearances() const
    {
        const auto* current = draft();
        return current ? current->appearances : manifest.appearances;
    }

    const assets::Appearance& AssetBrowserEntry::selectedAppearance() const
    {
        const auto& choices = appearances();
        return variant ? choices.variants.at(variant - 1) : choices.defaults;
    }

    uint32_t AssetBrowserEntry::applyCommand(const ToolCommand&                      command,
                                             uint32_t                                selection,
                                             std::span<const assets::AppearancePart> parts)
    {
        if (!valid)
            return selection;
        const auto source = command.uintValue
                                ? std::optional(static_cast<assets::MaterialColorSource>(command.uintValue - 1))
                                : std::nullopt;
        if (command.type == ToolCommandType::PreviewColor)
        {
            preview = source;
            return selection;
        }
        if (command.type == ToolCommandType::SelectAppearance)
        {
            if (command.uintValue <= appearances().variants.size())
                variant = command.uintValue;
            return selection;
        }
        if (command.type == ToolCommandType::SelectMaterial)
        {
            if (command.uintValue < parts.size())
                material = command.uintValue;
            return selection;
        }
        if (!editable)
            return selection;
        switch (command.type)
        {
        case ToolCommandType::Undo:
        case ToolCommandType::Redo:
        {
            const bool  redo = command.type == ToolCommandType::Redo;
            const auto* edit = history.pending(redo);
            if (!edit)
                return selection;
            history.advance(redo);
            variant    = redo ? edit->variant : edit->previousVariant;
            editStatus = history.dirty() ? "Unsaved asset changes" : "Asset matches disk";
            return redo ? edit->selection : edit->previousSelection;
        }
        case ToolCommandType::SaveAsset:
            if (sourceMissing || !history.dirty())
                return selection;
            manifest    = assets::saveAssetEdits(manifestPath, colliders(), appearances(), parts, manifest);
            displayName = manifest.displayName;
            history.markSaved();
            editStatus = "Saved asset. Rebuild to stage the manifest.";
            return selection;
        case ToolCommandType::RevertAsset:
            if (sourceMissing)
                valid = false;
            else
                manifest = assets::loadAssetManifestOrThrow(manifestPath);
            history = {};
            variant = material = 0;
            preview.reset();
            editStatus = "Reloaded asset from disk";
            return 0;
        default:
            break;
        }

        Draft before{colliders(), appearances()};
        auto  after       = before;
        auto& choices     = after.appearances;
        auto& current     = variant ? choices.variants.at(variant - 1) : choices.defaults;
        auto  selected    = selection;
        auto  nextVariant = variant;
        switch (command.type)
        {
        case ToolCommandType::EditCollider:
            selected = ColliderInspector::edit(after.colliders, selection, command.collider, &manifest.bounds);
            if (selected && manifest.collisionNode.empty() &&
                std::holds_alternative<physics::TriangleMesh>(after.colliders.at(selected - 1).geometry))
                throw std::invalid_argument("Mesh colliders require a collision node");
            if (selected)
                after.colliders.at(selected - 1).validatePlacement(glm::scale(glm::mat4(1), manifest.scale));
            break;
        case ToolCommandType::NewAppearance:
        case ToolCommandType::RenameAppearance:
        case ToolCommandType::DuplicateAppearance:
        {
            if (command.value.find_first_not_of(" \t\r\n") == std::string::npos ||
                std::ranges::find(choices.variants, command.value, &assets::Appearance::name) != choices.variants.end())
                throw std::invalid_argument("Choose a unique, nonempty appearance name");
            if (command.type == ToolCommandType::RenameAppearance)
            {
                if (variant)
                    current.name = command.value;
                break;
            }
            auto added = command.type == ToolCommandType::DuplicateAppearance ? current : assets::Appearance{};
            added.name = command.value;
            choices.variants.push_back(std::move(added));
            nextVariant = static_cast<uint32_t>(choices.variants.size());
            break;
        }
        case ToolCommandType::DeleteAppearance:
            if (variant)
                choices.variants.erase(choices.variants.begin() + variant - 1);
            nextVariant = 0;
            break;
        case ToolCommandType::SetAppearanceColor:
            current.colorSource = source;
            break;
        case ToolCommandType::SetMaterialColor:
        {
            if (material >= parts.size())
                return selection;
            const auto& name = parts[material].material;
            std::erase_if(current.materials,
                          [&](const auto& entry)
                          {
                              return entry.material == name;
                          });
            if (source)
                current.materials.push_back({name, *source});
            break;
        }
        case ToolCommandType::ResetVisibility:
            current.parts.clear();
            break;
        case ToolCommandType::SetPartVisible:
        case ToolCommandType::SetMaterialVisible:
            if (command.index >= parts.size())
                return selection;
            {
                const auto& target = parts[command.index];
                const auto  inherited =
                    variant ? assets::resolveAppearance(parts, choices) : std::vector<assets::PartStyle>{};
                for (size_t i = 0; i < parts.size(); ++i)
                {
                    const auto& part = parts[i];
                    if (part.material != target.material ||
                        (command.type == ToolCommandType::SetPartVisible && part.node != target.node))
                        continue;
                    std::erase_if(current.parts,
                                  [&](const auto& entry)
                                  {
                                      return entry.node == part.node && entry.material == part.material;
                                  });
                    if (command.boolValue != (!variant || inherited[i].visible))
                        current.parts.push_back({part.node, part.material, command.boolValue});
                }
            }
            break;
        default:
            throw std::invalid_argument("Unknown asset command");
        }
        if (before == after)
            return selection;
        if (before.appearances != after.appearances)
            assets::validateAppearances(parts, choices);
        history.record({std::move(before), std::move(after), variant, nextVariant, selection, selected});
        variant    = nextVariant;
        editStatus = "Unsaved asset changes  |  Save before adding this asset to World";
        return selected;
    }

    void AssetBrowserSession::refresh(const std::vector<std::filesystem::path>& roots)
    {
        namespace fs     = std::filesystem;
        const auto first = std::ranges::find_if(roots,
                                                [](const auto& path)
                                                {
                                                    return fs::is_directory(path);
                                                });
        if (first == roots.end())
            return;
        const auto          models  = fs::weakly_canonical(*first);
        const auto          root    = models.parent_path();
        const bool          changed = listing.refresh({models, root / "prefabs", root / "scenes", root / "particles"});
        decltype(revisions) next;
        for (const auto& file : listing.files())
        {
            std::error_code error;
            const auto      time = fs::last_write_time(file, error);
            next.emplace(file, std::pair{time, fs::file_size(file, error)});
        }
        if (!changed && next == revisions &&
            std::ranges::none_of(entries,
                                 [](const auto& entry)
                                 {
                                     return entry.sourceMissing && !entry.valid;
                                 }))
            return;
        revisions = std::move(next);

        std::unordered_map<std::string, AssetBrowserEntry> previous;
        for (auto& entry : entries)
            if (!entry.prefab)
                previous.emplace(entry.manifestPath, std::move(entry));
        entries.clear();
        const auto projectAssets = fs::weakly_canonical(GtsPaths::getProjectRoot() / "resources/assets");
        std::shared_ptr<scene::CompositionLibrary> library;
        scene::CompositionLibrary::References      users;
        std::string                                diagnostics;
        try
        {
            library = std::make_shared<scene::CompositionLibrary>(root);
            users   = library->validateProject();
        }
        catch (const std::exception& error)
        {
            diagnostics = error.what();
        }

        for (const auto& file : listing.files())
        {
            const auto relative = file.lexically_relative(root);
            const bool model    = *relative.begin() == "assets" && file.filename() == "asset.json";
            if (!model && *relative.begin() != "prefabs")
                continue;
            auto& entry        = entries.emplace_back();
            entry.manifestPath = file.generic_string();
            entry.resourcePath = model ? file.lexically_relative(models).generic_string() : relative.generic_string();
            entry.displayName  = model ? file.parent_path().filename().string() : file.stem().string();
            try
            {
                if (!library)
                    throw std::runtime_error(diagnostics);
                assets::AssetKey key;
                if (model)
                {
                    if (auto old = previous.extract(entry.manifestPath); old)
                    {
                        entry               = std::move(old.mapped());
                        entry.sourceMissing = false;
                    }
                    entry.editable = models == projectAssets;
                    if (!entry.history.dirty())
                    {
                        const auto loaded = assets::loadAssetManifestOrThrow(entry.manifestPath);
                        if (!entry.valid || entry.manifest != loaded)
                        {
                            entry.history = {};
                            entry.variant = entry.material = 0;
                            entry.preview.reset();
                            entry.editStatus.clear();
                        }
                        entry.manifest = loaded;
                    }
                    entry.displayName    = entry.manifest.displayName;
                    key                  = {assets::AssetKind::Model, entry.manifest.id};
                    const auto thumbnail = assets::expectedCookedThumbnailPath(fs::path("resources/assets") /
                                                                               entry.manifest.sourceModelPath);
                    entry.thumbnail      = fs::is_regular_file(thumbnail) ? thumbnail.generic_string() : "";
                }
                else
                {
                    entry.prefab = library->load(file);
                    glm::vec3  low(std::numeric_limits<float>::max());
                    glm::vec3  high(std::numeric_limits<float>::lowest());
                    const auto include =
                        [&](const auto& self, const std::vector<scene::Node>& nodes, const glm::mat4& parent) -> void
                    {
                        for (const auto& node : nodes)
                        {
                            const auto  matrix  = parent * node.local.getModelMatrix();
                            const auto* visual  = std::get_if<scene::Visual>(&node.source);
                            const auto* terrain = std::get_if<scene::Terrain>(&node.source);
                            if (visual || terrain)
                            {
                                assets::AssetManifestBounds box;
                                if (visual)
                                    box = library->catalog().model(visual->modelId).bounds;
                                else
                                {
                                    const auto [bottom, top] = std::ranges::minmax(terrain->heights);
                                    box.min                  = {-terrain->size.x / 2, bottom, -terrain->size.y / 2};
                                    box.max                  = {terrain->size.x / 2, top, terrain->size.y / 2};
                                }
                                const auto middle = glm::vec3(matrix * glm::vec4((box.min + box.max) * 0.5f, 1));
                                const auto half   = (box.max - box.min) * 0.5f;
                                const auto extent = glm::abs(glm::vec3(matrix[0])) * half.x +
                                                    glm::abs(glm::vec3(matrix[1])) * half.y +
                                                    glm::abs(glm::vec3(matrix[2])) * half.z;
                                low               = glm::min(low, middle - extent);
                                high              = glm::max(high, middle + extent);
                            }
                            if (const auto* link = std::get_if<scene::PrefabReference>(&node.source))
                                self(self, link->definition->children, matrix);
                            else
                                self(self, node.children, matrix);
                        }
                    };
                    include(include, entry.prefab->children, glm::mat4(1));
                    if (low.x <= high.x)
                        entry.prefabBounds = {low, high};
                    entry.displayName = entry.prefab->name;
                    key               = {assets::AssetKind::Prefab, entry.prefab->id};
                }
                entry.catalog = std::shared_ptr<const assets::AssetCatalog>(library, &library->catalog());
                entry.users   = users[key];
                entry.valid   = true;
                entry.error.clear();
            }
            catch (const std::exception& error)
            {
                entry.valid = false;
                entry.error = error.what();
            }
        }
        // Keep orphaned edits visible until explicitly discarded.
        for (auto& [file, entry] : previous)
            if (entry.history.dirty())
            {
                entry.sourceMissing = true;
                entries.push_back(std::move(entry));
            }
        std::ranges::sort(entries, {}, &AssetBrowserEntry::manifestPath);
        clampSelection();
        applyFilter();
    }

    const std::vector<AssetBrowserEntry>& AssetBrowserSession::assets() const
    {
        return entries;
    }

    std::size_t AssetBrowserSession::displayedIndex() const
    {
        if (!entries.empty() && entries[selectedEntry].matches)
            return selectedEntry;

        // Preview the first match without replacing the user's explicit selection.
        const auto first = std::ranges::find(entries, true, &AssetBrowserEntry::matches);
        return static_cast<std::size_t>(first - entries.begin());
    }

    const AssetBrowserEntry* AssetBrowserSession::selected() const
    {
        const auto index = displayedIndex();
        return index == entries.size() ? nullptr : &entries[index];
    }

    AssetBrowserEntry* AssetBrowserSession::selected()
    {
        const auto index = displayedIndex();
        return index == entries.size() ? nullptr : &entries[index];
    }

    const std::string& AssetBrowserSession::filter() const
    {
        return search;
    }

    void AssetBrowserSession::setFilter(std::string query)
    {
        search = std::move(query);
        applyFilter();
    }

    void AssetBrowserSession::applyFilter()
    {
        for (auto& entry : entries)
            entry.matches = toolui::matchesSearch(entry.displayName, search) ||
                            toolui::matchesSearch(entry.resourcePath, search) ||
                            (entry.valid && toolui::matchesSearch(entry.key(), search));
    }

    void AssetBrowserSession::select(const std::string& key)
    {
        selectedKey = key;
        clampSelection();
    }

    void AssetBrowserSession::clampSelection()
    {
        if (entries.empty())
        {
            // Preserve a launch preset until the first scan finds manifests.
            selectedEntry = 0;
            return;
        }

        if (!selectedKey.empty())
        {
            const auto it = std::ranges::find(entries, selectedKey, &AssetBrowserEntry::key);
            if (it != entries.end())
            {
                selectedEntry = static_cast<size_t>(std::distance(entries.begin(), it));
                selectedKey   = it->key();
                return;
            }
        }

        selectedEntry = std::min(selectedEntry, entries.size() - 1u);
        selectedKey   = entries[selectedEntry].key();
    }
} // namespace gts::tools
