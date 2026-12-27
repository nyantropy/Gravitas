#include "GtsModelResource.h"
#include "GtsPreparedModelDefinition.h"

#include <string>
#include <utility>

#include "GtsModelImportBundle.h"
#include "GtsAnimationClipValidation.h"
#include "GtsAnimationPlayback.h"

struct GtsModelResource::ClipBinding
{
    std::optional<GtsAnimationClipBinding> playback;
    GtsAnimationClipValidationResult       validation;
};

GtsModelResource::GtsModelResource(std::filesystem::path identity, GtsModelImportBundle bundle)
    : identity(std::move(identity)), definitions(std::make_unique<const GtsModelImportBundle>(std::move(bundle)))
{
    // Bind once while loading. All instances borrow the same immutable clips and hierarchies.
    const auto uses = hierarchyUses();
    bindings.reserve(clips().size());
    for (const auto& clip : clips())
    {
        auto& byUse = bindings.emplace_back();
        byUse.reserve(uses.size());
        for (const auto& use : uses)
        {
            auto& binding    = byUse.emplace_back();
            binding.playback = GtsAnimationClipBinding::bind(*use.hierarchy, clip, binding.validation);
        }
    }
}

GtsModelResource::~GtsModelResource() = default;

GtsModelResource::GtsModelResource(std::filesystem::path identity, GtsPreparedModelDefinition model)
    : identity(std::move(identity)), prepared(std::make_unique<const GtsPreparedModelDefinition>(std::move(model)))
{
}

const GtsModelAsset* GtsModelResource::canonicalModel() const
{
    return definitions && definitions->model ? &*definitions->model : nullptr;
}

const GtsPreparedModelDefinition* GtsModelResource::preparedModel() const
{
    return prepared.get();
}

std::span<const GtsModelNode> GtsModelResource::nodes() const
{
    return definitions ? std::span<const GtsModelNode>(definitions->model->nodes) : prepared->nodes;
}

std::span<const uint32_t> GtsModelResource::rootNodes() const
{
    return definitions ? std::span<const uint32_t>(definitions->model->rootNodes) : prepared->rootNodes;
}

std::size_t GtsModelResource::meshCount() const
{
    return definitions ? definitions->model->meshes.size() : prepared->meshes.size();
}

std::span<const GtsAnimationClipAsset> GtsModelResource::clips() const
{
    return definitions ? std::span<const GtsAnimationClipAsset>(definitions->animationClips)
                       : std::span<const GtsAnimationClipAsset>{};
}

const GtsAnimationClipBinding*
GtsModelResource::clipBinding(uint32_t index, uint32_t use, GtsAnimationClipValidationResult& validation) const
{
    const auto& binding = bindings.at(index).at(use);
    if (binding.playback)
        return &*binding.playback;
    validation = binding.validation;
    return nullptr;
}

std::vector<GtsModelClipInfo> GtsModelResource::listClips() const
{
    const auto                    animations = clips();
    const auto                    uses       = hierarchyUses();
    std::vector<GtsModelClipInfo> result;
    result.reserve(animations.size());
    for (uint32_t index = 0; index < animations.size(); ++index)
    {
        const auto&           clip = animations[index];
        std::vector<uint32_t> compatibleUses;
        for (uint32_t use = 0; use < uses.size(); ++use)
        {
            if (bindings[index][use].playback)
                compatibleUses.push_back(use);
        }
        if (!compatibleUses.empty())
            result.push_back(
                {GtsModelClipReference(this, index, clip.durationSeconds), clip.name, std::move(compatibleUses)});
    }
    return result;
}

GtsModelClipLookupResult GtsModelResource::findClip(std::string_view        name,
                                                    std::optional<uint32_t> hierarchyUseIndex) const
{
    const auto failure = [&](const char* code, const std::string& message)
    {
        return GtsModelClipLookupResult{{},
                                        {{GtsModelDiagnosticSeverity::Error,
                                          code,
                                          message,
                                          identity.string() + ": clips[" + std::string(name) + "]"}}};
    };
    if (hierarchyUseIndex && (!definitions || *hierarchyUseIndex >= definitions->model->hierarchyUses.size()))
    {
        return failure("model.clip.hierarchy_use", "Invalid hierarchy-use index " + std::to_string(*hierarchyUseIndex));
    }
    std::optional<uint32_t> found;
    for (uint32_t index = 0; index < clips().size(); ++index)
    {
        if (clips()[index].name != name)
        {
            continue;
        }
        if (found)
        {
            return failure("model.clip.ambiguous", "Multiple clips have this name; name lookup is ambiguous");
        }
        found = index;
    }
    if (!found)
    {
        return failure("model.clip.missing", "No clip with the requested name");
    }
    if (hierarchyUseIndex)
    {
        const auto& validation = bindings[*found][*hierarchyUseIndex].validation;
        if (!validation.isValid())
        {
            auto result = failure("model.clip.incompatible",
                                  "Clip is incompatible with hierarchy use " + std::to_string(*hierarchyUseIndex));
            for (const auto& diagnostic : validation.diagnostics)
            {
                result.diagnostics.push_back(
                    {GtsModelDiagnosticSeverity::Error, diagnostic.code, diagnostic.message, diagnostic.location});
            }
            return result;
        }
    }
    return {GtsModelClipReference(this, *found, clips()[*found].durationSeconds), {}};
}

const GtsAnimationClipAsset* GtsModelResource::clip(GtsModelClipReference reference) const
{
    return reference.model() == this && reference.index() < clips().size() ? &clips()[reference.index()] : nullptr;
}

GtsModelCapabilities GtsModelResource::capabilities() const
{
    bool hierarchy = false;
    for (const auto& node : nodes())
    {
        hierarchy = hierarchy || !node.children.empty();
    }
    return {meshCount() != 0,
            hierarchy,
            definitions && !definitions->hierarchies.empty(),
            definitions && !definitions->model->skinBindings.empty(),
            !clips().empty()};
}

std::span<const GtsModelHierarchyUse> GtsModelResource::hierarchyUses() const
{
    return definitions ? std::span<const GtsModelHierarchyUse>(definitions->model->hierarchyUses)
                       : std::span<const GtsModelHierarchyUse>{};
}

std::span<const GtsModelSkinBinding> GtsModelResource::skinBindings() const
{
    return definitions ? std::span<const GtsModelSkinBinding>(definitions->model->skinBindings)
                       : std::span<const GtsModelSkinBinding>{};
}

const std::filesystem::path& GtsModelResource::identityPath() const
{
    return identity;
}
