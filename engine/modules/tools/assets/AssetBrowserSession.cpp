#include "Uuid.h"
#include "TextureCooker.h"
#include "AssetBrowserSession.h"
#include "AssetManifestPaths.h"
#include "GtsJsonParser.h"
#include "RuntimeAssetPolicy.h"
#include "AssetSerializers.h"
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
#include <utility>
#include <variant>
namespace gts::tools
{
    std::string ProjectAsset::key() const
    {
        if (texture)
            return "texture:" + texture->id;
        if (surface)
            return "material:" + surface->id;
        if (prefab)
            return "prefab:" + prefab->id;
        return valid ? "model:" + manifest.id : manifestPath;
    }

    AssetDocument::AssetDocument(const ProjectAsset& saved) : ProjectAsset(saved)
    {
        if (surface)
        {
            for (auto& [key, entry] : catalog->entries())
                if (key.kind == assets::AssetKind::Model)
                    previewModels.push_back(key.id);
            refreshTextures();
        }
        if (prefab)
        {
            composition               = std::make_shared<CompositionDocument>();
            composition->path         = manifestPath;
            composition->content      = *prefab;
            composition->revision     = revision;
            composition->definitionId = composition->openedId = prefab->id;
        }
    }

    void AssetDocument::refreshTextures()
    {
        textures.clear();
        for (auto& texture : assets::surfaceTextures)
        {
            auto& choices = textures[texture.key];
            choices.push_back("");
            for (const auto& [key, file] : catalog->entries())
                if (key.kind == assets::AssetKind::Texture && file.textureRole == texture.role)
                    choices.push_back(key.id);
        }
    }

    bool AssetDocument::dirty() const
    {
        return composition ? composition->dirty() : (surface && !revision) || history.dirty();
    }

    void AssetBrowserSession::finishSurface(const std::string& id, bool saved)
    {
        for (auto& [key, doc] : documents)
        {
            auto target = doc.pendingAssignments.extract(id);
            if (!target)
                continue;
            select(key);
            if (saved)
            {
                const auto& binding = target.mapped();
                if (doc.selectedAppearance().name != binding.variant || doc.material != binding.slot)
                {
                    doc.editStatus = "Material saved. Slot or variant changed, choose the material to assign it.";
                    return;
                }
                doc.catalog = std::make_shared<assets::AssetCatalog>(doc.catalog->resources());
                ToolCommand assign(ToolCommandType::AssignSurface);
                assign.value = id;
                doc.applyCommand(assign, doc.collider, binding.parts);
            }
            return;
        }
    }
    void
    AssetBrowserSession::createSurface(const std::filesystem::path& path, assets::MaterialResource surface, bool copy)
    {
        ProjectAsset item;
        item.catalog = std::make_shared<assets::AssetCatalog>(GtsPaths::getProjectRoot() / "resources");
        if (item.catalog->entries().contains({assets::AssetKind::Material, surface.id}) ||
            documents.contains("material:" + surface.id))
            throw std::runtime_error("Material ID already used: " + surface.id);
        item.displayName  = surface.displayName;
        item.surface      = std::move(surface);
        item.manifestPath = path.generic_string();
        item.resourcePath = path.lexically_relative(item.catalog->resources()).generic_string();
        item.valid = item.editable = true;
        AssetDocument doc(item);
        if (copy)
            doc.applyCommand(ToolCommandType::SaveAsset, 0, {});
        documents.emplace(item.key(), std::move(doc));
        select(item.key());
    }
    const assets::MaterialResource& AssetDocument::currentSurface() const
    {
        const auto* current = draft();
        return current ? current->surface.value() : surface.value();
    }
    void AssetBrowserSession::openComposition(std::shared_ptr<CompositionDocument> doc)
    {
        const auto   root = GtsPaths::getProjectRoot() / "resources";
        ProjectAsset item;
        item.manifestPath = doc->path.generic_string();
        item.resourcePath = doc->path.lexically_relative(root).generic_string();
        item.displayName  = doc->content.name;
        item.prefab       = std::make_shared<scene::Composition>(doc->content);
        item.catalog      = std::make_shared<assets::AssetCatalog>(root);
        item.prefabBounds = doc->content.visualBounds(*item.catalog);
        item.valid = item.editable = true;
        const auto key             = item.key();
        auto [it, added]           = documents.try_emplace(key, item);
        if (!added && it->second.composition != doc && doc->creating)
            throw std::runtime_error("A document is already open for " + key);
        if (added || !it->second.dirty())
            it->second.composition = std::move(doc);
        select(key);
    }

    const TextureSettings& AssetDocument::currentTexture() const
    {
        const auto* pending = draft();
        return pending ? pending->texture.value() : texture.value();
    }

    bool AssetDocument::canPlace() const
    {
        return valid && !texture && !surface && error.empty() && !sourceMissing && !dirty();
    }

    const AssetDocument::Draft* AssetDocument::draft() const
    {
        if (!history.dirty())
            return nullptr;
        if (const auto* applied = history.pending(false))
            return &applied->after;

        // Undoing back past the save point can leave every retained edit on the redo side.
        return &history.pending(true)->before;
    }

    const std::vector<physics::ColliderShape>& AssetDocument::colliders() const
    {
        const auto* current = draft();
        return current ? current->colliders : manifest.colliders;
    }

    const assets::AssetAppearances& AssetDocument::appearances() const
    {
        const auto* current = draft();
        return current ? current->appearances : manifest.appearances;
    }

    const assets::Appearance& AssetDocument::selectedAppearance() const
    {
        const auto& choices = appearances();
        return variant ? choices.variants.at(variant - 1) : choices.defaults;
    }

    uint32_t AssetDocument::applyCommand(const ToolCommand&                      command,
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
        if (surface && command.type == ToolCommandType::PreviewSurface)
        {
            previewShape = command.uintValue;
            camera       = {};
            return selection;
        }
        if (!editable)
            return selection;
        if (texture && command.type == ToolCommandType::EditTexture)
        {
            Draft before;
            before.texture = currentTexture();
            auto after     = before;
            if (command.value == "role")
                after.texture->role = assets::textureRoles.at(command.uintValue);
            else if (command.value == "mipmaps")
                after.texture->mipmaps = command.uintValue != 0;
            if (before != after)
                history.record({before, after});
            return selection;
        }
        if (surface && command.type == ToolCommandType::EditSurface)
        {
            Draft before{{}, {}, currentSurface()};
            auto  after = before;
            auto& next  = *after.surface;
            if (command.value == "shader")
            {
                next.unlit = command.uintValue == 1;
                if (next.unlit)
                {
                    assets::MaterialResource reset;
                    reset.id          = next.id;
                    reset.displayName = next.displayName;
                    reset.unlit       = true;
                    reset.baseColor   = next.baseColor;
                    reset.baseTexture = next.baseTexture;
                    next              = reset;
                }
            }
            if (command.index < 3)
            {
                if (command.value == "baseColor")
                    next.baseColor[command.index] = command.floatValue;
                if (command.value == "rimColor")
                    next.rimColor[command.index] = command.floatValue;
                if (command.value == "emission")
                    next.emission[command.index] = command.floatValue;
            }
            for (auto& p : assets::surfaceParameters)
                if (command.value == p.key)
                    next.*p.value = command.floatValue;
            for (auto& t : assets::surfaceTextures)
                if (command.value == t.key)
                    next.*t.value = textures.at(t.key).at(command.uintValue);
            if (next.ramp.empty())
            {
                const assets::MaterialResource defaults;
                next.rimColor = {};
                for (auto& p : assets::surfaceParameters)
                    if (p.toon)
                        next.*p.value = defaults.*p.value;
            }
            if (after != before)
                history.record({before, after});
            editStatus = "Unsaved material";
            return selection;
        }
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
        case ToolCommandType::SaveModelAs:
        {
            namespace fs    = std::filesystem;
            const bool copy = command.type == ToolCommandType::SaveModelAs;
            if (texture)
            {
                if (!dirty())
                    return selection;
                const auto next = currentTexture();
                if (next.role != texture->role && !users.empty())
                    throw std::runtime_error("Clear texture assignments before changing its usage.");
                PendingSave save(manifestPath, revision);
                GtsJsonParser::replaceFile(save.stagingPath(),
                                           GtsJsonValue::Object{{"version", 1},
                                                                {"id", next.id},
                                                                {"displayName", displayName},
                                                                {"role", next.role},
                                                                {"mipmaps", next.mipmaps}});
                revision = save.publish();
                texture  = next;
                history.markSaved();
                editStatus = "Saved texture settings. Rebuild to recook.";
                return selection;
            }
            if (surface)
            {
                if (!dirty())
                    return selection;
                const auto& root  = catalog->resources();
                const auto  value = currentSurface();
                if (!revision && assets::AssetCatalog(root).entries().contains({assets::AssetKind::Material, value.id}))
                    throw std::runtime_error("Material ID already exists: " + value.id);
                PendingSave source(manifestPath, revision);
                value.save(source.stagingPath(), *catalog);
                const auto path = assets::materialProduct("resources", value.id);
                if (fs::weakly_canonical("resources") == fs::weakly_canonical(root))
                    throw std::runtime_error("Choose a separate runtime directory");
                PendingSave cooked(path, sourceRevision(path));
                std::string error;
                if (!rendering::MaterialAssetSerializer::writeFile(value.cook(*catalog), cooked.stagingPath(), &error))
                    throw std::runtime_error(error);
                cooked.checkSource();
                revision = source.publish();
                cooked.publish();
                surface = value;
                history.markSaved();
                editStatus = "Saved material";
                return selection;
            }
            if (sourceMissing || (!copy && !history.dirty()))
                return selection;
            if (!error.empty())
                throw std::runtime_error(error);
            const assets::AssetCatalog project(catalog->resources());
            const auto                 check = [&](const assets::Appearance& look)
            {
                for (const auto& [slot, id] : look.assignments)
                    if (!id.empty())
                        project.material(id);
            };
            check(appearances().defaults);
            for (auto& look : appearances().variants)
                check(look);
            const fs::path sourcePath(manifestPath);
            PendingSave    save(sourcePath, revision);
            save.checkSource();
            fs::copy_file(sourcePath, save.stagingPath());
            auto updated = assets::saveAssetEdits(save.stagingPath(), colliders(), appearances(), parts, manifest);
            if (copy)
            {
                ResourceTarget target;
                target.name            = command.value;
                target.type            = ResourceType::Model;
                const auto dir         = sourcePath.parent_path();
                target.folder          = dir.parent_path().lexically_relative(catalog->resources());
                target.source          = dir / fs::path(manifest.sourceModelPath).filename();
                const auto destination = target.destination();
                auto       json        = GtsJsonParser::loadFile(save.stagingPath());
                json.set("id", Uuid::generate());
                json.set("displayName", target.name);
                const auto staging = destination.string() + ".pending";
                if (!fs::create_directory(staging))
                    throw std::runtime_error("Model copy already pending: " + target.name);
                try
                {
                    for (const auto& path : {manifest.sourceModelPath, manifest.baseColorTexturePath})
                    {
                        if (path.empty())
                            continue;
                        const auto file = fs::path(path).filename();
                        fs::copy_file(dir / file, fs::path(staging) / file);
                    }
                    GtsJsonParser::replaceFile(fs::path(staging) / "asset.json", json);
                    save.checkSource();
                    fs::rename(staging, destination);
                }
                catch (...)
                {
                    std::error_code ignored;
                    fs::remove_all(staging, ignored);
                    throw;
                }
                editStatus = "Saved copy " + target.name + ". Rebuild to stage the new model.";
                return selection;
            }
            revision    = save.publish();
            manifest    = std::move(updated);
            displayName = manifest.displayName;
            history.markSaved();
            editStatus = "Saved asset. Rebuild to stage the manifest.";
            return selection;
        }
        case ToolCommandType::RevertAsset:
        {
            const auto observed = sourceRevision(manifestPath);
            if (texture)
            {
                const assets::AssetCatalog project(catalog->resources());
                const auto&                saved = project.resolve({assets::AssetKind::Texture, texture->id});
                texture->role                    = saved.textureRole;
                texture->mipmaps                 = saved.mipmaps;
                revision                         = observed;
                history                          = {};
                return selection;
            }
            if (surface)
            {
                if (revision)
                {
                    auto loaded = assets::loadMaterial(manifestPath, *catalog);
                    if (loaded.id != surface->id)
                        throw std::runtime_error("Material ID changed. Reopen this file.");
                    surface     = loaded;
                    revision    = observed;
                    displayName = loaded.displayName;
                }
                history    = {};
                editStatus = "Reverted material";
                return 0;
            }
            auto loaded = assets::loadAssetManifestOrThrow(manifestPath);
            if (loaded.id != manifest.id)
                throw std::runtime_error("Model identity changed. Close this document and open the new ID.");
            revision = observed;
            manifest = std::move(loaded);
            history  = {};
            variant = material = 0;
            preview.reset();
            editStatus = "Reloaded asset from disk";
            return 0;
        }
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
        case ToolCommandType::AssignSurface:
        {
            if (material >= parts.size())
                return selection;
            const auto& slot = parts[material].material;
            if (command.uintValue == 1)
                current.assignments.erase(slot);
            else if (command.uintValue == 2)
                current.assignments[slot] = "";
            else
            {
                std::string id = command.value;
                if (command.uintValue >= 3)
                {
                    uint32_t index = 3;
                    for (auto& [key, file] : catalog->entries())
                        if (key.kind == assets::AssetKind::Material && index++ == command.uintValue)
                        {
                            id = key.id;
                            break;
                        }
                }
                catalog->material(id);
                current.assignments[slot] = id;
            }
            break;
        }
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

    void AssetBrowserSession::refresh(const std::vector<std::filesystem::path>& roots,
                                      bool                                      chooseDefault,
                                      const MarkerToolCatalog*                  markers)
    {
        namespace fs     = std::filesystem;
        const auto first = std::ranges::find_if(roots,
                                                [](const auto& path)
                                                {
                                                    return fs::is_directory(path.parent_path());
                                                });
        if (first == roots.end())
            return;
        const auto models        = fs::weakly_canonical(*first);
        const auto root          = models.parent_path();
        const bool changed       = listing.refresh({models, root / "prefabs", root / "particles", root / "materials"});
        const bool imagesChanged = metadata.refresh({root / "textures", root / "pictures", root / "fonts"});
        decltype(revisions) next;
        for (const auto* collection : {&metadata, &listing})
            for (const auto& file : collection->files())
            {
                std::error_code error;
                const auto      time = fs::last_write_time(file, error);
                next.emplace(file, std::pair{time, fs::file_size(file, error)});
            }
        if (!changed && !imagesChanged && next == revisions)
            return;
        next.swap(revisions);
        const auto modified = [&](const fs::path& path)
        {
            const auto old     = next.find(path);
            const auto current = revisions.find(path);
            return old == next.end() || current == revisions.end() || old->second != current->second;
        };

        const auto projectAssets = fs::weakly_canonical(GtsPaths::getProjectRoot() / "resources/assets");
        std::shared_ptr<scene::CompositionLibrary> library;
        scene::CompositionLibrary::References      users;
        std::string                                diagnostics;
        try
        {
            std::map<std::string, fs::path> discovered;
            for (const auto& file : listing.files())
            {
                if (fs::weakly_canonical(file) != file)
                    throw std::runtime_error("Project files must resolve inside their category: " + file.string());
            }
            library = std::make_shared<scene::CompositionLibrary>(root);
            users   = library->validateProject();
            for (const auto& [key, location] : library->catalog().entries())
                if (key.kind == assets::AssetKind::Particle)
                    discovered.emplace("particle:" + key.id, location.path);
            paths = std::move(discovered);
        }
        catch (const std::exception& error)
        {
            diagnostics = error.what();
            library.reset();
        }

        // A partially written or conflicting manifest cannot replace the last coherent snapshot.
        if (!library && std::ranges::any_of(index->entries, &ProjectAsset::valid))
        {
            for (auto& entry : index->entries)
                entry.error = diagnostics;
            for (auto& [key, doc] : documents)
                doc.error = diagnostics;
            return;
        }

        std::map<fs::path, std::string> modelIds;
        if (library)
            for (const auto& [key, file] : library->catalog().entries())
                if (key.kind != assets::AssetKind::Prefab)
                    modelIds.emplace(file.path, key.id);

        index = std::make_shared<ProjectIndex>();
        if (library)
            index->catalog = std::shared_ptr<const assets::AssetCatalog>(library, &library->catalog());
        for (auto& [key, file] : paths)
            if (key.starts_with("particle:"))
                index->effects.push_back(key.substr(9));
        auto& entries = index->entries;
        for (const auto& file : listing.files())
        {
            const auto relative = file.lexically_relative(root);
            const bool model    = *relative.begin() == "assets" && file.filename() == "asset.json";
            const bool surface  = *relative.begin() == "materials";
            if (!model && !surface && *relative.begin() != "prefabs")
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
                if (surface)
                {
                    entry.revision    = sourceRevision(file);
                    entry.editable    = models == projectAssets;
                    entry.surface     = library->catalog().material(modelIds.at(file));
                    entry.displayName = entry.surface->displayName;
                    key               = {assets::AssetKind::Material, entry.surface->id};
                }
                else if (model)
                {
                    entry.revision       = sourceRevision(file);
                    entry.editable       = models == projectAssets;
                    entry.manifest       = library->catalog().model(modelIds.at(file));
                    entry.displayName    = entry.manifest.displayName;
                    key                  = {assets::AssetKind::Model, entry.manifest.id};
                    const auto thumbnail = assets::expectedCookedThumbnailPath(fs::path("resources/assets") /
                                                                               entry.manifest.sourceModelPath);
                    entry.thumbnail      = fs::is_regular_file(thumbnail) ? thumbnail.generic_string() : "";
                }
                else
                {
                    entry.revision     = sourceRevision(file);
                    entry.editable     = models == projectAssets;
                    entry.prefab       = library->load(file);
                    entry.prefabBounds = entry.prefab->visualBounds(library->catalog());
                    entry.displayName  = entry.prefab->name;
                    key                = {assets::AssetKind::Prefab, entry.prefab->id};
                }
                entry.catalog = std::shared_ptr<const assets::AssetCatalog>(library, &library->catalog());
                entry.users   = users[key];
                entry.valid   = true;
                entry.error   = diagnostics;
            }
            catch (const std::exception& error)
            {
                entry.valid = false;
                entry.error = error.what();
            }
        }
        if (index->catalog)
            for (const auto& [key, file] : index->catalog->entries())
            {
                if (key.kind != assets::AssetKind::Texture)
                    continue;
                auto& entry        = entries.emplace_back();
                entry.catalog      = index->catalog;
                entry.valid        = true;
                entry.editable     = models == projectAssets;
                entry.texture      = TextureSettings{key.id, file.textureRole, file.mipmaps};
                entry.resourcePath = file.path.lexically_relative(root).generic_string();
                entry.displayName  = file.displayName;
                entry.manifestPath = file.path.string() + ".meta";
                entry.revision     = sourceRevision(entry.manifestPath);
                entry.users        = users[key];
                const auto staged  = fs::path("resources") / entry.resourcePath;
                if (fs::exists(assets::expectedCookedTextureAssetPath(staged)) && fs::exists(staged.string() + ".meta"))
                {
                    const auto                 settings = GtsJsonParser::loadFile(staged.string() + ".meta");
                    rendering::TextureCookRole role;
                    if (settings.requireString("id") == key.id &&
                        rendering::parseTextureCookRole(settings.requireString("role"), role))
                    {
                        entry.thumbnail      = staged.generic_string();
                        entry.thumbnailSpace = rendering::colorSpaceForTextureCookRole(role);
                    }
                }
            }
        std::ranges::sort(entries, {}, &ProjectAsset::manifestPath);
        // Keep orphaned edits visible until explicitly discarded.
        for (auto& [key, doc] : documents)
        {
            const auto saved  = std::ranges::find(entries, key, &ProjectAsset::key);
            doc.sourceMissing = saved == entries.end();
            if (!doc.sourceMissing)
            {
                doc.manifestPath   = saved->manifestPath;
                doc.resourcePath   = saved->resourcePath;
                doc.thumbnail      = saved->thumbnail;
                doc.thumbnailSpace = saved->thumbnailSpace;
                doc.displayName    = saved->displayName;
                if (doc.composition)
                    doc.composition->path = saved->manifestPath;
            }
            if (doc.surface && index->catalog)
            {
                doc.catalog = index->catalog;
                doc.refreshTextures();
            }
            if (doc.surface && !doc.revision)
            {
                doc.sourceMissing = false;
                continue;
            }
            if (doc.composition)
            {
                auto& draft = *doc.composition;
                if (draft.creating)
                    doc.sourceMissing = false;
                if (!library || doc.sourceMissing)
                    continue;
                try
                {
                    if (saved != entries.end() && saved->revision != draft.revision && !draft.creating)
                    {
                        if (draft.dirty())
                        {
                            doc.error = "Source changed. Save as a copy or discard and reopen";
                            continue;
                        }
                        if (!saved->valid)
                            throw std::runtime_error(saved->error);
                        if (markers)
                            CompositionDocument::validate(*saved->prefab, *markers);
                        draft.content        = *saved->prefab;
                        draft.revision       = saved->revision;
                        draft.history        = {};
                        draft.refreshPreview = true;
                    }
                    const auto changedDependency = [&](const auto& self, const std::vector<scene::Node>& nodes) -> bool
                    {
                        for (const auto& node : nodes)
                        {
                            if (const auto* link = std::get_if<scene::PrefabReference>(&node.source))
                            {
                                if (modified(library->catalog().resolve({assets::AssetKind::Prefab, link->id}).path) ||
                                    self(self, link->definition->children))
                                    return true;
                            }
                            if (const auto* visual = std::get_if<scene::Visual>(&node.source))
                                if (modified(
                                        library->catalog().resolve({assets::AssetKind::Model, visual->modelId}).path))
                                    return true;
                            if (const auto* effect = std::get_if<scene::Effect>(&node.source))
                                if (modified(
                                        library->catalog().resolve({assets::AssetKind::Particle, effect->id}).path))
                                    return true;
                            if (self(self, node.children))
                                return true;
                        }
                        return false;
                    };
                    if (changedDependency(changedDependency, draft.content.children))
                    {
                        auto updated = draft.content;
                        library->resolveReferences(updated);
                        if (updated.references(draft.definitionId))
                            throw std::runtime_error("Circular prefab link");
                        draft.content        = std::move(updated);
                        draft.refreshPreview = true;
                    }
                }
                catch (const std::exception& failure)
                {
                    doc.error = failure.what();
                    continue;
                }
                if (saved != entries.end())
                {
                    doc.catalog      = saved->catalog;
                    doc.users        = saved->users;
                    doc.error        = saved->error;
                    doc.prefab       = saved->prefab;
                    doc.prefabBounds = saved->prefabBounds;
                    doc.displayName  = doc.composition->content.name;
                }
                continue;
            }
            if (doc.sourceMissing)
                continue;
            doc.users   = saved->users;
            doc.error   = saved->error;
            doc.catalog = saved->catalog;
            if (!doc.history.dirty())
                doc.revision = saved->revision;
            if (!doc.history.dirty() && (doc.texture != saved->texture || doc.manifest != saved->manifest ||
                                         doc.surface != saved->surface || !doc.valid))
            {
                doc = AssetDocument{*saved};
            }
        }
        // Preview the first match without replacing the user's explicit selection.
        // Only initial discovery may select it. Filtering keeps the active document.
        // Preserve a launch preset until the first scan finds manifests.
        if (chooseDefault && !initialized && selectedKey.empty() && !entries.empty())
            selectedKey = entries.front().key();
        initialized = true;
        select(selectedKey);
        applyFilter();
    }

    const std::map<std::string, std::filesystem::path>& AssetBrowserSession::files() const
    {
        return paths;
    }

    std::shared_ptr<const ProjectIndex> AssetBrowserSession::projectIndex() const
    {
        return index;
    }
    const std::vector<ProjectAsset>& AssetBrowserSession::assets() const
    {
        return index->entries;
    }

    AssetDocument* AssetBrowserSession::document(const std::string& key)
    {
        if (auto it = documents.find(key); it != documents.end())
            return &it->second;
        const auto& entries = index->entries;
        auto        found   = std::ranges::find(entries, key, &ProjectAsset::key);
        if (found == entries.end())
            return nullptr;
        return &documents.emplace(key, AssetDocument{*found}).first->second;
    }

    const AssetDocument* AssetBrowserSession::selected() const
    {
        const auto it = documents.find(selectedKey);
        return it == documents.end() ? nullptr : &it->second;
    }

    AssetDocument* AssetBrowserSession::selected()
    {
        return document(selectedKey);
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
        for (auto& entry : index->entries)
            entry.matches = toolui::matchesSearch(entry.displayName, search) ||
                            toolui::matchesSearch(entry.resourcePath, search) ||
                            (entry.valid && toolui::matchesSearch(entry.key(), search));
    }

    const std::map<std::string, AssetDocument>& AssetBrowserSession::openDocuments() const
    {
        return documents;
    }

    void AssetBrowserSession::close()
    {
        documents.erase(selectedKey);
        selectedKey.clear();
    }

    void AssetBrowserSession::select(const std::string& key)
    {
        selectedKey = key;
        document(key);
    }
} // namespace gts::tools
