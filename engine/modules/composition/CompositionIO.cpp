#include "Uuid.h"
#include "water/WaterIO.h"
#include "SceneComposition.h"
#include "AssetColliders.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <unordered_set>
#include "GtsJsonParser.h"
#include "ParticleSchema.h"
#include "ColliderJson.h"

namespace gts::scene
{
    namespace
    {
        TransformComponent readTransform(const GtsJsonValue& value)
        {
            TransformComponent transform;
            transform.position = value.requireVec3("position");
            transform.rotation = value.requireVec3("rotation");
            transform.scale    = value.requireVec3("scale");
            if (glm::any(glm::equal(transform.scale, glm::vec3(0))))
                throw std::runtime_error("Composition scale cannot be zero");
            return transform;
        }

        GtsJsonValue writeTransform(const TransformComponent& transform)
        {
            return GtsJsonValue::Object{
                {"position", transform.position}, {"rotation", transform.rotation}, {"scale", transform.scale}};
        }

        std::optional<Marker> readMarker(const GtsJsonValue& owner)
        {
            if (!owner.find("marker"))
                return std::nullopt;
            const auto& json = owner.requireObject("marker");
            Marker      marker{json.requireNonBlankString("id"), json.requireNonBlankString("type"), {}};
            const auto& values = json.requireObject("values");
            for (const auto& [key, field] : values.asObject())
                if (!marker.values.emplace(key, values.requireNonBlankString(key)).second)
                    throw std::runtime_error(marker.id + ": duplicate field " + key);
            return marker;
        }

        GtsJsonValue writeMarker(const Marker& marker)
        {
            GtsJsonValue::Object fields;
            for (const auto& [key, value] : marker.values)
                fields.emplace_back(key, value);
            return GtsJsonValue::Object{{"id", marker.id}, {"type", marker.type}, {"values", std::move(fields)}};
        }

        std::vector<Node> readChildren(const GtsJsonValue& parent, const glm::mat4& parentWorld)
        {
            std::vector<Node>               nodes;
            std::unordered_set<std::string> names;
            for (const auto& entry : parent.requireArray("children"))
            {
                auto& node = nodes.emplace_back();
                node.name  = entry.requireNonBlankString("name");
                if (!names.insert(node.name).second)
                    throw std::runtime_error("Duplicate sibling name: " + node.name);

                node.marker      = readMarker(entry);
                node.local       = readTransform(entry.requireObject("local"));
                const auto& type = entry.requireString("type");
                if (type == "visual")
                {
                    auto& visual   = node.source.emplace<Visual>();
                    visual.modelId = entry.requireNonBlankString("modelId");
                    if (!Uuid::valid(visual.modelId))
                        throw std::invalid_argument("Invalid model UUID");
                    if (entry.find("appearance"))
                        visual.appearance = entry.requireNonBlankString("appearance");
                    visual.unlit = entry.find("unlitTint") != nullptr;
                    if (visual.unlit && entry.find("tint"))
                        throw std::runtime_error("Specify either tint or unlitTint for a visual");
                    if (visual.unlit || entry.find("tint"))
                    {
                        visual.tint = entry.requireVec3(visual.unlit ? "unlitTint" : "tint");
                        if (glm::any(glm::lessThan(visual.tint, glm::vec3(0))) ||
                            glm::any(glm::greaterThan(visual.tint, glm::vec3(1))))
                            throw std::runtime_error("Visual tint must be between zero and one");
                    }
                }
                else if (type == "waterSurface" || type == "watercourse" || type == "waterfall")
                {
                    const auto matrix = parentWorld * node.local.getModelMatrix();
                    try
                    {
                        auto water = readWater(entry);
                        water.geometry({glm::length(glm::vec3(matrix[0])),
                                        glm::length(glm::vec3(matrix[1])),
                                        glm::length(glm::vec3(matrix[2]))});
                        node.source = std::move(water);
                    }
                    catch (const std::exception& e)
                    {
                        throw std::invalid_argument(node.name + ": " + e.what());
                    }
                }
                else if (type == "terrain")
                {
                    auto& patch         = node.source.emplace<Terrain>();
                    patch.size          = {entry.requireFloat("width"), entry.requireFloat("depth")};
                    patch.cells         = {entry.requireInt32("cellsX"), entry.requireInt32("cellsZ")};
                    const auto& samples = entry.requireArray("heights");
                    patch.heights.clear();
                    for (const auto& value : samples)
                    {
                        const auto height = value.tryFloat();
                        if (!height)
                            throw std::invalid_argument("Invalid terrain height in " + node.name);
                        patch.heights.push_back(*height);
                    }
                    if (entry.find("tint"))
                        patch.tint = entry.requireVec3("tint");
                    if (entry.find("colors"))
                        for (const auto& sample : entry.requireArray("colors", 1))
                        {
                            const auto* rgb = sample.tryArray();
                            if (!rgb || rgb->size() != 3)
                                throw std::invalid_argument("Expected RGB samples in " + node.name);
                            auto& color = patch.colors.emplace_back();
                            for (int i = 0; i < 3; ++i)
                            {
                                const auto value = (*rgb)[i].tryFloat();
                                if (!value)
                                    throw std::invalid_argument("Expected RGB numbers in " + node.name);
                                color[i] = *value;
                            }
                        }
                    patch.validate();
                }
                else if (type == "pointLight")
                {
                    auto& light = node.source.emplace<PointLightComponent>();
                    light.color = entry.requireVec3("color");
                    if (glm::any(glm::lessThan(light.color, glm::vec3(0))))
                        throw std::runtime_error("Negative light color");
                    light.intensity    = entry.floatOr("intensity", light.intensity, {0});
                    light.range        = entry.floatOr("range", light.range, {0});
                    light.falloff      = entry.floatOr("falloff", light.falloff, {0, 1});
                    light.priority     = entry.int32Or("priority", light.priority);
                    light.castsShadows = entry.boolOr("castsShadows", light.castsShadows);
                    light.enabled      = entry.boolOr("enabled", light.enabled);
                }
                else if (type == "effect")
                {
                    auto& effect = node.source.emplace<Effect>();
                    effect.id    = entry.requireNonBlankString("effectId");
                    if (!Uuid::valid(effect.id))
                        throw std::invalid_argument("Invalid particle effect UUID");
                    effect.intensityScale   = entry.floatOr("intensityScale", effect.intensityScale, {0});
                    effect.emissionStrength = entry.floatOr("emissionStrength", effect.emissionStrength, {0});
                    effect.enabled          = entry.boolOr("enabled", effect.enabled);
                }
                else if (type == "prefab")
                {
                    const auto& name = entry.requireNonBlankString("prefabId");
                    if (!Uuid::valid(name) || entry.find("children"))
                        throw std::runtime_error("Invalid prefab placement: " + node.name);
                    node.source = PrefabReference{name, nullptr};
                }
                else if (type != "group")
                    throw std::runtime_error("Unknown composition node type: " + type);

                const auto world = parentWorld * node.local.getModelMatrix();
                if (entry.find("colliders"))
                {
                    try
                    {
                        node.colliders = physics::readColliders(entry, world);
                        node.validateColliders(*node.colliders);
                    }
                    catch (const std::invalid_argument& error)
                    {
                        throw std::invalid_argument(node.name + ": " + error.what());
                    }
                }
                if (entry.find("children"))
                    node.children = readChildren(entry, world);
            }
            return nodes;
        }

        Composition readComposition(const GtsJsonValue& json)
        {
            const auto version = json.requireInt32("version");
            if (version != assets::CompositionVersion)
                throw std::runtime_error("Unsupported composition version " + std::to_string(version) + ", expected " +
                                         std::to_string(assets::CompositionVersion));
            const auto placement = readTransform(json.requireObject("placement"));
            const auto id        = json.requireNonBlankString("id");
            if (!Uuid::valid(id))
                throw std::invalid_argument("Invalid composition ID: " + id);
            Composition result{json.requireNonBlankString("name"),
                               placement,
                               readChildren(json, placement.getModelMatrix()),
                               id,
                               readMarker(json)};
            result.markers(glm::mat4(1));
            return result;
        }

        GtsJsonValue::Array writeChildren(const std::vector<Node>& nodes)
        {
            GtsJsonValue::Array entries;
            entries.reserve(nodes.size());
            for (const auto& node : nodes)
            {
                GtsJsonValue::Object entry{{"name", node.name}, {"local", writeTransform(node.local)}};
                if (node.marker)
                    entry.emplace_back("marker", writeMarker(*node.marker));
                if (const auto* visual = std::get_if<Visual>(&node.source))
                {
                    entry.emplace_back("type", "visual");
                    entry.emplace_back("modelId", visual->modelId);
                    if (!visual->appearance.empty())
                        entry.emplace_back("appearance", visual->appearance);
                    if (visual->unlit || visual->tint != glm::vec3(1))
                        entry.emplace_back(visual->unlit ? "unlitTint" : "tint", visual->tint);
                }
                else if (const auto* water = std::get_if<Water>(&node.source))
                    writeWater(entry, *water);
                else if (const auto* patch = std::get_if<Terrain>(&node.source))
                {
                    patch->validate();
                    entry.emplace_back("type", "terrain");
                    if (patch->tint != glm::vec3(1))
                        entry.emplace_back("tint", patch->tint);
                    if (!patch->colors.empty())
                        entry.emplace_back("colors", GtsJsonValue::Array(patch->colors.begin(), patch->colors.end()));
                    entry.emplace_back("width", patch->size.x);
                    entry.emplace_back("depth", patch->size.y);
                    entry.emplace_back("cellsX", patch->cells.x);
                    entry.emplace_back("cellsZ", patch->cells.y);
                    entry.emplace_back("heights", GtsJsonValue::Array(patch->heights.begin(), patch->heights.end()));
                }
                else if (const auto* light = std::get_if<PointLightComponent>(&node.source))
                {
                    entry.emplace_back("type", "pointLight");
                    entry.emplace_back("color", light->color);
                    entry.emplace_back("intensity", light->intensity);
                    entry.emplace_back("range", light->range);
                    entry.emplace_back("falloff", light->falloff);
                    entry.emplace_back("priority", light->priority);
                    entry.emplace_back("castsShadows", light->castsShadows);
                    entry.emplace_back("enabled", light->enabled);
                }
                else if (const auto* effect = std::get_if<Effect>(&node.source))
                {
                    entry.emplace_back("type", "effect");
                    entry.emplace_back("effectId", effect->id);
                    entry.emplace_back("intensityScale", effect->intensityScale);
                    entry.emplace_back("emissionStrength", effect->emissionStrength);
                    entry.emplace_back("enabled", effect->enabled);
                }
                else if (const auto* prefab = std::get_if<PrefabReference>(&node.source))
                {
                    entry.emplace_back("type", "prefab");
                    entry.emplace_back("prefabId", prefab->id);
                }
                else
                    entry.emplace_back("type", "group");
                if (node.colliders)
                    entry.emplace_back("colliders", physics::writeColliders(*node.colliders));
                if (!node.children.empty())
                    entry.emplace_back("children", writeChildren(node.children));
                entries.emplace_back(std::move(entry));
            }
            return entries;
        }

    } // namespace
    void Node::validateColliders(const std::vector<physics::ColliderShape>& shapes) const
    {
        if (std::holds_alternative<Water>(source))
            throw std::invalid_argument("Water is cosmetic and cannot own colliders");
        if (std::holds_alternative<Terrain>(source))
            throw std::invalid_argument("Terrain provides its own collision surface");
        if (std::holds_alternative<Visual>(source))
            return;
        for (const auto& shape : shapes)
            if (std::holds_alternative<physics::TriangleMesh>(shape.geometry))
                throw std::invalid_argument("Mesh colliders require a visual asset");
    }

    void Terrain::validate() const
    {
        const auto validSample = [](glm::vec3 color)
        {
            return glm::all(glm::greaterThanEqual(color, glm::vec3(0))) &&
                   glm::all(glm::lessThanEqual(color, glm::vec3(1)));
        };
        if (!(size.x >= 0.5f && size.x <= 256 && size.y >= 0.5f && size.y <= 256) || cells.x < 1 || cells.x > 256 ||
            cells.y < 1 || cells.y > 256 || heights.size() != static_cast<size_t>((cells.x + 1) * (cells.y + 1)) ||
            !std::ranges::all_of(heights,
                                 [](float h)
                                 {
                                     return std::isfinite(h);
                                 }))
            throw std::invalid_argument("Invalid terrain dimensions or height samples");
        if (!validSample(tint) || (!colors.empty() && colors.size() != heights.size()) ||
            !std::ranges::all_of(colors, validSample))
            throw std::invalid_argument("Expected one RGB color in [0,1] per terrain sample");
    }

    std::vector<ResolvedMarker> Composition::markers(const glm::mat4& placementMatrix) const
    {
        std::vector<ResolvedMarker>          result;
        std::unordered_set<std::string_view> ids;
        const auto                           check = [&](const Marker& value)
        {
            if (!validCompositionName(value.id) || !validCompositionName(value.type) || !ids.insert(value.id).second)
                throw std::runtime_error(name + ": invalid or duplicate marker " + value.id + " (" + value.type + ")");
            for (const auto& [key, field] : value.values)
                if (!validCompositionName(key))
                    throw std::runtime_error(value.id + ": invalid marker field " + key);
        };
        if (marker)
            check(*marker);
        const auto visit = [&](const auto& self, const std::vector<Node>& branch, const glm::mat4& parent) -> void
        {
            for (const auto& node : branch)
            {
                const auto matrix = parent * node.local.getModelMatrix();
                if (node.marker)
                {
                    check(*node.marker);
                    result.push_back({node, matrix});
                }
                self(self, node.children, matrix);
            }
        };
        visit(visit, children, placementMatrix);
        return result;
    }

    std::string Composition::nextMarkerId(std::string_view type) const
    {
        const auto existing = markers(glm::mat4(1));
        for (size_t n = 1;; ++n)
        {
            auto candidate = std::string(type) + "_" + std::to_string(n);
            if ((!marker || marker->id != candidate) && std::ranges::none_of(existing,
                                                                             [&](const auto& entry)
                                                                             {
                                                                                 return entry.node.marker->id ==
                                                                                        candidate;
                                                                             }))
                return candidate;
        }
    }

    void Composition::renewMarkerIds(Node& duplicate) const
    {
        std::unordered_set<std::string> used;
        if (marker)
            used.insert(marker->id);
        for (const auto& entry : markers(glm::mat4(1)))
            used.insert(entry.node.marker->id);
        const auto renew = [&](const auto& self, Node& node) -> void
        {
            if (node.marker)
                for (size_t n = 1;; ++n)
                {
                    auto id = node.marker->type + "_" + std::to_string(n);
                    if (used.insert(id).second)
                    {
                        node.marker->id = std::move(id);
                        break;
                    }
                }
            for (auto& child : node.children)
                self(self, child);
        };
        renew(renew, duplicate);
    }

    bool validCompositionName(std::string_view name)
    {
        constexpr auto allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-";
        return !name.empty() && name.find_first_not_of(allowed) == std::string_view::npos;
    }

    CompositionLibrary::CompositionLibrary(std::filesystem::path resources)
        : root(std::move(resources)), assetsById(root)
    {
    }

    const assets::AssetCatalog& CompositionLibrary::catalog() const
    {
        return assetsById;
    }

    std::shared_ptr<const Composition> CompositionLibrary::prefab(const std::string& id)
    {
        return load(assetsById.resolve({assets::AssetKind::Prefab, id}).path);
    }

    Node CompositionLibrary::placement(const assets::AssetKey& key)
    {
        Node node;
        if (key.kind != assets::AssetKind::Model && key.kind != assets::AssetKind::Prefab &&
            key.kind != assets::AssetKind::Particle)
            throw std::invalid_argument("Asset cannot be placed");
        node.name = assetsById.resolve(key).displayName;
        if (key.kind == assets::AssetKind::Prefab)
            node.source = PrefabReference{key.id, prefab(key.id)};
        else if (key.kind == assets::AssetKind::Particle)
            node.source = Effect{key.id};
        else
        {
            node.source      = Visual{key.id};
            node.local.scale = assetsById.model(key.id).scale;
        }
        return node;
    }

    CompositionLibrary::References CompositionLibrary::validateProject()
    {
        References users;
        const auto inspect = [&](const auto& self, const std::string& path, const std::vector<Node>& nodes) -> void
        {
            for (const auto& node : nodes)
            {
                const auto where = path + " / " + node.name;
                if (const auto* visual = std::get_if<Visual>(&node.source))
                    users[{assets::AssetKind::Model, visual->modelId}].push_back(where);
                if (const auto* link = std::get_if<PrefabReference>(&node.source))
                    users[{assets::AssetKind::Prefab, link->id}].push_back(where);
                if (const auto* effect = std::get_if<Effect>(&node.source))
                    users[{assets::AssetKind::Particle, effect->id}].push_back(where);
                if (const auto* water = std::get_if<Water>(&node.source))
                {
                    users[{assets::AssetKind::Texture, water->appearance.textureId}].push_back(where);
                    const auto* fall = std::get_if<Waterfall>(&water->shape);
                    if (fall && !fall->sprayId.empty())
                        users[{assets::AssetKind::Particle, fall->sprayId}].push_back(where);
                }
                self(self, where, node.children);
            }
        };
        for (const auto& [key, file] : assetsById.entries())
            if (key.kind == assets::AssetKind::Model)
            {
                const auto& looks  = assetsById.model(key.id).appearances;
                const auto  record = [&](const assets::Appearance& look)
                {
                    for (const auto& [slot, id] : look.assignments)
                        if (!id.empty())
                        {
                            const auto where =
                                file.displayName + " / " + (look.name.empty() ? "Defaults" : look.name) + " / " + slot;
                            if (!assetsById.entries().contains({assets::AssetKind::Material, id}))
                                throw std::runtime_error(where + ": unknown material ID " + id);
                            users[{assets::AssetKind::Material, id}].push_back(where);
                        }
                };
                record(looks.defaults);
                for (const auto& variant : looks.variants)
                    record(variant);
            }
            else if (key.kind == assets::AssetKind::Prefab)
                inspect(inspect, file.path.lexically_relative(root).generic_string(), prefab(key.id)->children);
        if (std::filesystem::exists(root / "scenes"))
            throw std::runtime_error("Unsupported scenes directory. Author hierarchies as prefabs.");
        for (const auto& [key, file] : assetsById.entries())
        {
            if (key.kind == assets::AssetKind::Font)
            {
                const auto font = GtsJsonParser::loadFile(file.path);
                users[{assets::AssetKind::Texture, font.requireNonBlankString("atlasId")}].push_back(file.displayName);
            }
            if (key.kind == assets::AssetKind::Material)
                for (const auto& field : assets::surfaceTextures)
                {
                    const auto& id = assetsById.material(key.id).*field.value;
                    if (!id.empty())
                        users[{assets::AssetKind::Texture, id}].push_back(file.displayName);
                }
            if (key.kind == assets::AssetKind::Particle)
            {
                try
                {
                    const auto effect = GtsJsonParser::loadFile(file.path);
                    if (effect.findUInt32("schemaVersion") != CurrentParticleEffectSchemaVersion)
                        throw std::invalid_argument("Expected particle schema " +
                                                    std::to_string(CurrentParticleEffectSchemaVersion));
                    for (const auto& emitter : effect.requireArray("emitters", 1))
                        for (const auto& module : emitter.requireArray("modules", 1))
                        {
                            if (module.requireString("type") != "renderer.basic")
                                continue;
                            const auto& fields  = module.requireObject("parameters");
                            const auto& texture = fields.requireString("textureId");
                            if (!texture.empty())
                            {
                                const assets::AssetKey image{assets::AssetKind::Texture, texture};
                                if (!assets::supportsParticleTexture(assetsById.resolve(image).textureRole))
                                    throw std::invalid_argument("Expected particle or base-color texture: " + texture);
                                users[image].push_back(file.displayName + " / " + emitter.requireString("id"));
                            }
                            const auto& id = fields.requireString("modelId");
                            if (id.empty() && fields.findUInt32("primitive") == 0)
                                continue;
                            assetsById.model(id);
                            users[{assets::AssetKind::Model, id}].push_back(
                                file.path.lexically_relative(root).generic_string() + " / " +
                                emitter.requireString("id"));
                        }
                }
                catch (const std::exception& error)
                {
                    throw std::runtime_error(file.path.string() + ": " + error.what());
                }
            }
        }
        return users;
    }

    void CompositionLibrary::resolveReferences(Composition& content)
    {
        const auto resolve = [&](const auto& self, std::vector<Node>& nodes) -> void
        {
            for (auto& node : nodes)
            {
                try
                {
                    if (auto* link = std::get_if<PrefabReference>(&node.source))
                        link->definition = prefab(link->id);
                    if (const auto* visual = std::get_if<Visual>(&node.source))
                    {
                        const auto& variants = assetsById.model(visual->modelId).appearances.variants;
                        if (!visual->appearance.empty() &&
                            std::ranges::find(variants, visual->appearance, &assets::Appearance::name) ==
                                variants.end())
                            throw std::runtime_error("Unknown appearance: " + visual->appearance);
                    }
                    if (const auto* water = std::get_if<Water>(&node.source))
                        water->validate(assetsById);
                    if (const auto* effect = std::get_if<Effect>(&node.source))
                        assetsById.resolve({assets::AssetKind::Particle, effect->id});
                    self(self, node.children);
                }
                catch (const std::exception& error)
                {
                    throw std::runtime_error(node.name + ": " + error.what());
                }
            }
        };
        resolve(resolve, content.children);
    }

    std::shared_ptr<const Composition> CompositionLibrary::load(const std::filesystem::path& path)
    {
        const auto source            = std::filesystem::absolute(path).lexically_normal();
        const auto [entry, inserted] = documents.try_emplace(source);
        if (!inserted)
        {
            if (!entry->second)
                throw std::runtime_error("Circular prefab reference: " + source.string());
            return entry->second;
        }

        try
        {
            auto document = std::make_shared<Composition>(readComposition(GtsJsonParser::loadFile(source)));
            resolveReferences(*document);
            entry->second = document;
            return document;
        }
        catch (const std::exception& error)
        {
            documents.erase(entry);
            throw std::runtime_error(source.filename().string() + ": " + error.what());
        }
    }

    std::vector<SpatialBounds> Composition::spatialBounds(const assets::AssetCatalog& catalog,
                                                          const glm::mat4&            placementMatrix,
                                                          bool                        includeColliders) const
    {
        std::vector<SpatialBounds> result;
        const auto                 include =
            [&](const auto& self, const std::vector<scene::Node>& nodes, const glm::mat4& parent) -> void
        {
            for (const auto& node : nodes)
            {
                const auto  matrix  = parent * node.local.getModelMatrix();
                const auto* visual  = std::get_if<scene::Visual>(&node.source);
                const auto* terrain = std::get_if<scene::Terrain>(&node.source);
                const auto* water   = std::get_if<Water>(&node.source);
                const auto* model   = visual ? &catalog.model(visual->modelId) : nullptr;
                if (visual || terrain || water)
                {
                    assets::AssetManifestBounds box;
                    if (visual)
                        box = model->bounds;
                    else if (water)
                        box = water
                                  ->geometry({glm::length(glm::vec3(matrix[0])),
                                              glm::length(glm::vec3(matrix[1])),
                                              glm::length(glm::vec3(matrix[2]))})
                                  .bounds;
                    else
                    {
                        const auto [bottom, top] = std::ranges::minmax(terrain->heights);
                        box.min                  = {-terrain->size.x / 2, bottom, -terrain->size.y / 2};
                        box.max                  = {terrain->size.x / 2, top, terrain->size.y / 2};
                    }
                    result.push_back({node, box.transformed(matrix), includeColliders && terrain != nullptr});
                }
                if (includeColliders && (node.colliders || model))
                {
                    if (node.colliders)
                        node.validateColliders(*node.colliders);
                    for (const auto& shape : node.colliders ? *node.colliders : model->colliders)
                    {
                        shape.validatePlacement(matrix);
                        const auto                  pose = matrix * shape.localBoundsTransform().getModelMatrix();
                        assets::AssetManifestBounds box;
                        if (std::holds_alternative<physics::TriangleMesh>(shape.geometry))
                            box = assets::collisionMeshBounds(*model, catalog.resources());
                        result.push_back({node, box.transformed(pose), true});
                    }
                }
                if (const auto* link = std::get_if<scene::PrefabReference>(&node.source))
                {
                    if (!link->definition || link->definition->id != link->id)
                        throw std::invalid_argument("Unresolved prefab: " + link->id);
                    self(self, link->definition->children, matrix);
                }
                else
                    self(self, node.children, matrix);
            }
        };
        include(include, children, placementMatrix);
        return result;
    }

    assets::AssetManifestBounds Composition::visualBounds(const assets::AssetCatalog& catalog) const
    {
        glm::vec3 low(std::numeric_limits<float>::max());
        glm::vec3 high(std::numeric_limits<float>::lowest());
        for (const auto& entry : spatialBounds(catalog, glm::mat4(1), false))
        {
            low  = glm::min(low, entry.bounds.min);
            high = glm::max(high, entry.bounds.max);
        }
        if (low.x <= high.x)
            return {low, high};
        return {glm::vec3(0), glm::vec3(0)};
    }

    bool Composition::references(std::string_view prefabId) const
    {
        const auto contains = [&](const auto& self, const std::vector<Node>& nodes) -> bool
        {
            for (const auto& node : nodes)
            {
                if (const auto* link = std::get_if<PrefabReference>(&node.source))
                {
                    if (link->id == prefabId || (link->definition && link->definition->references(prefabId)))
                        return true;
                }
                else if (self(self, node.children))
                    return true;
            }
            return false;
        };
        return contains(contains, children);
    }

    void Composition::save(const std::filesystem::path& path) const
    {
        GtsJsonValue::Object fields{{"version", assets::CompositionVersion},
                                    {"id", id},
                                    {"name", name},
                                    {"placement", writeTransform(placement)},
                                    {"children", writeChildren(children)}};
        if (marker)
            fields.emplace_back("marker", writeMarker(*marker));
        const GtsJsonValue document(std::move(fields));
        // Only replace the previous file with a document that passes the loader's checks.
        readComposition(document);
        GtsJsonParser::replaceFile(path, document);
    }

} // namespace gts::scene
