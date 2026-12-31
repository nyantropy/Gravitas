#include "CompositionDocument.h"
#include "GtsPaths.h"
#include <stdexcept>
#include <algorithm>
#include <charconv>

namespace gts::tools
{
    void CompositionDocument::redirectTargets(const NodePath& from, const std::optional<NodePath>& to)
    {
        for (auto it = effectTargets.begin(); it != effectTargets.end();)
        {
            auto& target = it->second;
            if (target.size() >= from.size() && std::equal(from.begin(), from.end(), target.begin()))
            {
                if (!to)
                {
                    it = effectTargets.erase(it);
                    continue;
                }
                target.erase(target.begin(), target.begin() + from.size());
                target.insert(target.begin(), to->begin(), to->end());
            }
            ++it;
        }
    }

    bool CompositionDocument::dirty() const
    {
        return creating || history.dirty();
    }

    MarkerTarget CompositionDocument::target(const scene::Node* node)
    {
        if (!node)
            return MarkerTarget::Definition;
        if (std::holds_alternative<scene::PrefabReference>(node->source))
            return MarkerTarget::Prefab;
        if (std::holds_alternative<scene::Visual>(node->source))
            return MarkerTarget::Model;
        if (std::holds_alternative<std::monostate>(node->source))
            return MarkerTarget::Group;
        throw std::runtime_error(node->name + ": this object cannot carry a marker");
    }

    void CompositionDocument::validate(const scene::Composition& content, const MarkerToolCatalog& catalog)
    {
        const auto markers = content.markers(glm::mat4(1));
        const auto check   = [&](const scene::Marker& marker, const scene::Node* node)
        {
            const auto type = std::ranges::find(catalog.types, marker.type, &MarkerType::id);
            if (type == catalog.types.end())
                throw std::runtime_error("Unknown marker type " + marker.type);
            const auto location = (node ? node->name : content.name) + " / " + type->label;
            if (std::ranges::find(type->targets, target(node)) == type->targets.end())
                throw std::runtime_error(location + ": unsupported marker target");
            if (marker.values.size() != type->fields.size())
                throw std::runtime_error(location + ": unexpected fields");
            for (const auto& field : type->fields)
            {
                const auto entry = marker.values.find(field.key);
                if (entry == marker.values.end())
                    throw std::runtime_error(location + ": missing " + field.label);
                const auto& value = entry->second;
                if (!field.referenceType.empty())
                {
                    if (std::ranges::none_of(markers,
                                             [&](const auto& candidate)
                                             {
                                                 const auto& other = *candidate.node.marker;
                                                 return other.id == value && other.type == field.referenceType;
                                             }))
                        throw std::runtime_error(location + ": choose a local " + field.label);
                }
                else if (!field.choices.empty())
                {
                    if (std::ranges::find(field.choices, value) == field.choices.end())
                        throw std::runtime_error(location + ": invalid " + field.label + " " + value);
                }
                else
                {
                    int        number = 0;
                    const auto end    = value.data() + value.size();
                    const auto result = std::from_chars(value.data(), end, number);
                    if (result.ec != std::errc{} || result.ptr != end || number < field.minimum ||
                        number > field.maximum)
                        throw std::runtime_error(location + ": " + field.label + " must be " +
                                                 std::to_string(field.minimum) + " to " +
                                                 std::to_string(field.maximum));
                }
            }
        };
        if (content.marker)
            check(*content.marker, nullptr);
        for (const auto& entry : markers)
            check(*entry.node.marker, &entry.node);
        if (catalog.validate)
            catalog.validate(content);
    }

    void CompositionDocument::save(const MarkerToolCatalog& markers)
    {
        if (!scene::validCompositionName(fileName) || path.empty())
            throw std::runtime_error("Choose a project name before saving");
        scene::CompositionLibrary library(GtsPaths::getProjectRoot() / "resources");
        if (!sceneFile && !revision)
        {
            if (library.catalog().entries().contains({assets::AssetKind::Prefab, fileName}))
                throw std::runtime_error("Prefab ID already exists: " + fileName);
        }
        PendingSave save(path, revision);
        auto        saved = content;
        saved.id          = fileName;
        library.resolveReferences(saved);
        if (!sceneFile && saved.references(fileName))
            throw std::runtime_error("Circular prefab link: " + fileName);
        validate(saved, markers);
        saved.save(save.stagingPath());
        revision   = save.publish();
        content    = std::move(saved);
        openedName = fileName;
        creating   = false;
        history.markSaved();
    }
} // namespace gts::tools
