#include "GtsModelResource.h"
#include "GtsAnimationClipAsset.h"
#include "GtsModelInstance.h"
#include "GtsRealizedModel.h"
#include "GtsRealizedModelMaterials.h"
#include "GtsModelBindingPalette.h"
#include <stdexcept>
#include <utility>
#include <variant>

#include <algorithm>
#include <cmath>
#include <exception>
#include <iterator>
#include "GtsModelAsset.h"
#include "GtsModelSkin.h"
#include "GtsAnimationClipValidation.h"
#include "GtsAnimationPlayback.h"
#include "GtsAnimationPoseEvaluation.h"
#include "GtsSkinPaletteEvaluation.h"

GtsModelInstance::GtsModelInstance(GtsModelHandle                                   model,
                                   std::shared_ptr<const GtsRealizedModel>          geometry,
                                   std::shared_ptr<const GtsRealizedModelMaterials> materials)
    : resource(std::move(model)), realized(std::move(geometry)), materialSet(std::move(materials)),
      lifetime(std::make_shared<const int>(0))
{
}

std::span<const gts::assets::AppearancePart> GtsModelInstance::appearanceParts() const
{
    return realized->parts;
}

std::span<const gts::assets::PartStyle>
GtsModelInstance::setAppearance(const gts::assets::AssetAppearances&            appearances,
                                const std::string&                              variant,
                                std::optional<gts::assets::MaterialColorSource> preview)
{
    if (realized->parts.empty())
        throw std::invalid_argument("Appearance selection requires authored model parts");
    auto styles = gts::assets::resolveAppearance(realized->parts, appearances, variant, preview);
    std::vector<MaterialInstanceHandle> assigned(styles.size());
    for (size_t i = 0; i < styles.size(); ++i)
        if (!styles[i].materialId.empty())
            assigned[i] = materialSet->sharedMaterial(styles[i].materialId);
    assignedMaterials = std::move(assigned);
    partStyles        = std::move(styles);
    return partStyles;
}

GtsModelInstanceStatus
GtsModelInstance::failure(const std::string& code, const std::string& message, std::optional<uint32_t> use) const
{
    auto context = resource ? resource->identityPath().string() : "model";
    if (use)
        context += ": hierarchyUse[" + std::to_string(*use) + "]";
    return {{{GtsModelDiagnosticSeverity::Error, code, message, context}}};
}

GtsModelInstanceStatus GtsModelInstance::initialize()
{
    if (!resource || !realized || realized->model != resource || !materialSet || !materialSet->belongsTo(*realized))
        return failure("model.instance.identity", "Model, geometry and live material scope must match");
    const auto uses = resource->hierarchyUses();
    occurrences.resize(uses.size());
    clothSurfaces.resize(clothGarments().size());
    for (uint32_t use = 0; use < uses.size(); ++use)
    {
        auto& occurrence      = occurrences[use];
        occurrence.useIndex   = use;
        occurrence.definition = uses[use].hierarchy.get();
        auto pose             = evaluateGtsDefaultPose(occurrence.hierarchy());
        if (!pose.succeeded())
        {
            auto result = failure("model.instance.default_pose", "Default pose initialization failed", use);
            for (const auto& error : pose.diagnostics())
                result.diagnostics.push_back(
                    {GtsModelDiagnosticSeverity::Error, error.code, error.message, error.location});
            return result;
        }
        occurrence.state.pose = *pose.pose();
    }
    for (uint32_t binding = 0; binding < resource->skinBindings().size(); ++binding)
    {
        const auto use = resource->skinBindings()[binding].hierarchyUseIndex;
        if (use >= occurrences.size())
            return failure("model.instance.binding", "Invalid hierarchy use for binding " + std::to_string(binding));
        occurrences[use].bindingPalettes.push_back({binding, {}});
    }
    for (const auto& node : realized->occurrences)
    {
        if (node.geometryIndex >= realized->geometry.size())
            return failure("model.instance.geometry", "Invalid geometry association");
        if (realized->geometry[node.geometryIndex].profile() == GtsGeometryProfile::Skinned &&
            (!node.skinBindingIndex || !node.hierarchyUseIndex ||
             *node.skinBindingIndex >= resource->skinBindings().size() ||
             resource->skinBindings()[*node.skinBindingIndex].hierarchyUseIndex != *node.hierarchyUseIndex))
            return failure("model.instance.binding", "Skinned occurrence has incompatible binding/use associations");
    }
    for (auto& occurrence : occurrences)
        if (auto result = evaluatePalettes(occurrence); !result.succeeded())
            return result;
    return {};
}

GtsModelInstanceStatus GtsModelInstance::evaluatePalettes(GtsAnimationOccurrence& occurrence) const
{
    for (auto& entry : occurrence.bindingPalettes)
    {
        const auto& binding = resource->skinBindings()[entry.skinBindingIndex].binding;
        // Initialization checks each binding against the default pose. Playback samples that same immutable hierarchy.
        const auto palette = occurrence.clipBinding
                                 ? evaluateGtsSkinMatrices(occurrence.pose().modelTransforms, binding.joints)
                                 : evaluateGtsSkinPalette(occurrence.pose(), binding, occurrence.hierarchy());
        if (!palette.succeeded())
        {
            auto result = failure("model.instance.palette",
                                  "Palette evaluation failed for binding " + std::to_string(entry.skinBindingIndex),
                                  occurrence.useIndex);
            for (const auto& error : palette.diagnostics())
                result.diagnostics.push_back(
                    {GtsModelDiagnosticSeverity::Error, error.code, error.message, error.location});
            return result;
        }
        entry.palette = *palette.palette();
    }
    return {};
}

std::span<const GtsModelCloth> GtsModelInstance::clothGarments() const
{
    const auto* model = resource->canonicalModel();
    return model ? std::span<const GtsModelCloth>(model->cloth) : std::span<const GtsModelCloth>{};
}

GtsAnimationOccurrenceReference GtsModelInstance::animationOccurrence(uint32_t use) const
{
    GtsAnimationOccurrenceReference result;
    if (use < occurrences.size())
    {
        result.lifetime   = lifetime;
        result.occurrence = &occurrences[use];
    }
    return result;
}

const GtsSkinPalette* GtsModelInstance::palette(uint32_t binding) const
{
    if (binding >= resource->skinBindings().size())
        return nullptr;
    const auto use = resource->skinBindings()[binding].hierarchyUseIndex;
    for (const auto& entry : occurrences[use].bindingPalettes)
        if (entry.skinBindingIndex == binding)
            return &entry.palette;
    return nullptr;
}

bool GtsModelInstance::validOverride(const MaterialOverride& replacement) const
{
    const auto scope = replacement.runtimeLifetime.lock();
    return materialSet && scope && scope == materialSet->scopeToken().lock() &&
           materialSet->isMaterialAlive(replacement.material);
}

bool GtsModelInstance::worldMaterialsValid() const
{
    return materialSet && materialSet->valid() && (!materialOverride || validOverride(*materialOverride)) &&
           std::all_of(slotOverrides.begin(),
                       slotOverrides.end(),
                       [this](const SlotOverride& entry)
                       {
                           return validOverride(entry.replacement);
                       });
}

std::vector<GtsModelMaterialBinding> GtsModelInstance::materialBindings() const
{
    std::vector<GtsModelMaterialBinding> bindings;
    if (!worldMaterialsValid())
        return bindings;

    const auto*       canonical = resource->canonicalModel();
    std::vector<bool> visited(realized->geometry.size());
    for (uint32_t occurrence = 0; occurrence < realized->occurrences.size(); ++occurrence)
    {
        const auto index = realized->occurrences[occurrence].geometryIndex;
        if (visited[index])
            continue;
        visited[index]        = true;
        const auto primitives = realized->geometry[index].primitives();
        for (uint32_t primitive = 0; primitive < primitives.size(); ++primitive)
        {
            const auto slot = materialSlot(occurrence, primitive);
            if (!slot || std::ranges::any_of(bindings,
                                             [&](const GtsModelMaterialBinding& binding)
                                             {
                                                 return materialSlotMatchesPrimitive(binding.slot, index, primitive);
                                             }))
                continue;

            const auto* source = std::get_if<uint32_t>(&primitives[primitive].material);
            const auto  name   = source && canonical ? canonical->materials.at(*source).name : std::string{};
            bindings.push_back({*slot, materialFor(occurrence, primitive), name});
        }
    }
    return bindings;
}

std::optional<GtsModelMaterialSlot> GtsModelInstance::materialSlot(uint32_t occurrenceIndex,
                                                                   uint32_t primitiveIndex) const
{
    if (occurrenceIndex >= realized->occurrences.size())
        return {};
    const auto geometryIndex = realized->occurrences[occurrenceIndex].geometryIndex;
    if (geometryIndex >= realized->geometry.size())
        return {};
    const auto primitives = realized->geometry[geometryIndex].primitives();
    if (primitiveIndex >= primitives.size() ||
        std::holds_alternative<std::monostate>(primitives[primitiveIndex].material))
        return {};
    // Bare integers or copied associations cannot establish model ownership.
    // Checked indices select an association in this instance before the token receives its owner.
    GtsModelMaterialSlot slot;
    slot.owner          = realized;
    slot.geometryIndex  = geometryIndex;
    slot.primitiveIndex = primitiveIndex;
    return slot;
}

bool GtsModelInstance::materialSlotMatchesPrimitive(const GtsModelMaterialSlot& slot,
                                                    uint32_t                    geometryIndex,
                                                    uint32_t                    primitiveIndex) const
{
    const auto& a = realized->geometry[slot.geometryIndex].primitives()[slot.primitiveIndex].material;
    const auto& b = realized->geometry[geometryIndex].primitives()[primitiveIndex].material;

    if (a.index() != b.index())
        return false;
    if (const auto* slot = std::get_if<uint32_t>(&a))
        return *slot == std::get<uint32_t>(b);
    if (const auto* external = std::get_if<GtsExternalMaterialReference>(&a))
    {
        const auto& other = std::get<GtsExternalMaterialReference>(b);
        return external->reference == other.reference && external->referenceDirectory == other.referenceDirectory;
    }
    return false; // Unassigned/default is not a logical slot.
}

bool GtsModelInstance::ownsMaterialSlot(const GtsModelMaterialSlot& slot) const
{
    return slot.owner.lock() == realized;
}

MaterialInstanceHandle GtsModelInstance::materialFor(uint32_t occurrenceIndex, uint32_t primitiveIndex) const
{
    // Both callers validate the entire material set and its overrides once before walking the primitives.
    if (occurrenceIndex >= realized->occurrences.size())
        return {};
    const auto geometryIndex = realized->occurrences[occurrenceIndex].geometryIndex;
    if (geometryIndex >= realized->geometry.size())
        return {};
    const auto primitives = realized->geometry[geometryIndex].primitives();
    if (primitiveIndex >= primitives.size())
        return {};
    for (const auto& entry : slotOverrides)
        if (materialSlotMatchesPrimitive(entry.slot, geometryIndex, primitiveIndex))
            return entry.replacement.material;
    if (materialOverride)
        return materialOverride->material;
    const auto part = realized->occurrences[occurrenceIndex].firstPart + primitiveIndex;
    if (part < partStyles.size() && !partStyles[part].materialId.empty())
        return assignedMaterials[part];
    return materialSet->materialFor(*realized, geometryIndex, primitiveIndex);
}

GtsModelInstanceStatus GtsModelInstance::setMaterialOverride(MaterialInstanceHandle   material,
                                                             std::weak_ptr<const int> runtimeScope)
{
    MaterialOverride replacement{material, std::move(runtimeScope)};
    if (!materialSet || !materialSet->valid() || !validOverride(replacement))
        return failure("model.instance.material_override",
                       "Override requires a live material in this instance's world");
    materialOverride = std::move(replacement);
    return {};
}

GtsModelInstanceStatus GtsModelInstance::setMaterialOverride(GtsModelMaterialSlot     slot,
                                                             MaterialInstanceHandle   material,
                                                             std::weak_ptr<const int> runtimeScope)
{
    if (!ownsMaterialSlot(slot))
        return failure("model.instance.material_slot", "Override requires a logical material slot from this model");
    MaterialOverride replacement{material, std::move(runtimeScope)};
    if (!materialSet || !materialSet->valid() || !validOverride(replacement))
        return failure("model.instance.material_override",
                       "Override requires a live material in this instance's world");
    for (auto& entry : slotOverrides)
        if (materialSlotMatchesPrimitive(entry.slot, slot.geometryIndex, slot.primitiveIndex))
        {
            entry.replacement = std::move(replacement);
            return {};
        }
    slotOverrides.push_back({std::move(slot), std::move(replacement)});
    return {};
}

void GtsModelInstance::clearMaterialOverride(GtsModelMaterialSlot slot)
{
    if (!ownsMaterialSlot(slot))
        return;
    std::erase_if(slotOverrides,
                  [&](const SlotOverride& entry)
                  {
                      return materialSlotMatchesPrimitive(entry.slot, slot.geometryIndex, slot.primitiveIndex);
                  });
}

void GtsModelInstance::clearMaterialOverrides()
{
    materialOverride.reset();
    slotOverrides.clear();
}

GtsModelInstanceStatus GtsModelInstance::play(uint32_t use, GtsModelClipReference reference, GtsPlaybackOptions options)
{
    if (use >= occurrences.size())
        return failure("model.instance.hierarchy_use", "Invalid hierarchy use", use);
    const auto* clip = resource->clip(reference);
    if (!clip)
        return failure("model.instance.clip", "Clip reference belongs to another model", use);
    if (!std::isfinite(options.blendSeconds) || options.blendSeconds < 0)
        return failure("model.instance.playback", "Blend duration must be finite and nonnegative", use);
    const auto& current = occurrences[use].state;
    if (occurrences[use].clip == reference && !options.restart && current.looping == options.looping &&
        current.speed == options.speed && current.reverse == options.reverse)
        return {}; // Idempotent gameplay selection.
    GtsAnimationClipValidationResult validation;
    const auto*                      binding = resource->clipBinding(reference.index(), use, validation);
    if (!binding)
    {
        auto result = failure("model.instance.clip", "Clip is incompatible with hierarchy occurrence", use);
        for (const auto& error : validation.diagnostics)
            result.diagnostics.push_back(
                {GtsModelDiagnosticSeverity::Error, error.code, error.message, error.location});
        return result;
    }
    auto next             = occurrences[use];
    next.clip             = reference;
    next.clipBinding      = *binding;
    next.state.activeClip = reference.index();
    next.state.speed      = options.speed;
    next.state.looping    = options.looping;
    next.state.reverse    = options.reverse;
    const double start    = options.reverse ? clip->durationSeconds : 0.0;
    if (current.activeClip && options.blendSeconds > 0 && options.speed > 0 && std::isfinite(options.speed) &&
        clip->durationSeconds > 0)
    {
        // Snapshot the published pose, including any interrupted blend. At time zero
        // its palettes and cloth surfaces are still valid for this occurrence.
        const double duration = options.looping ? options.blendSeconds
                                                : std::min(options.blendSeconds,
                                                           static_cast<double>(clip->durationSeconds) / options.speed);
        next.blend.emplace(*current.pose, duration);
        next.state.timeSeconds = start;
        next.state.completed   = false;
        occurrences[use]       = std::move(next);
        return {};
    }
    ++next.cutVersion;
    return sampleClip(std::move(next), start);
}

GtsModelInstanceStatus GtsModelInstance::seek(uint32_t use, double timeSeconds)
{
    if (use >= occurrences.size())
        return failure("model.instance.hierarchy_use", "Invalid hierarchy use", use);
    if (!occurrences[use].clipBinding)
        return failure("model.instance.clip", "Seeking requires an active clip", use);
    auto next = occurrences[use];
    ++next.seekVersion;
    return sampleClip(std::move(next), timeSeconds);
}

GtsModelInstanceStatus GtsModelInstance::stepSample(uint32_t use, bool reverse)
{
    if (use >= occurrences.size())
        return failure("model.instance.hierarchy_use", "Invalid hierarchy use", use);
    const auto& occurrence = occurrences[use];
    if (!occurrence.clip)
        return failure("model.instance.clip", "Stepping requires an active clip", use);

    // Compare at pose sampling precision. Tracks may have different key times.
    const auto& clip    = *resource->clip(*occurrence.clip);
    const float current = static_cast<float>(occurrence.state.timeSeconds);
    float       target  = reverse ? 0.0f : clip.durationSeconds;
    for (const auto& track : clip.tracks)
    {
        const auto& times = track.timesSeconds;
        if (reverse)
        {
            const auto key = std::ranges::lower_bound(times, current);
            if (key != times.begin())
                target = std::max(target, *std::prev(key));
        }
        else
        {
            const auto key = std::ranges::upper_bound(times, current);
            if (key != times.end())
                target = std::min(target, *key);
        }
    }
    return seek(use, target);
}

GtsModelInstanceStatus GtsModelInstance::commitPose(GtsAnimationOccurrence&& next)
{
    if (auto result = evaluatePalettes(next); !result.succeeded())
        return result;
    publishPose(std::move(next));
    return {};
}

void GtsModelInstance::publishPose(GtsAnimationOccurrence&& next)
{
    // A surface is relative to one evaluated pose. Other hierarchy uses can keep theirs.
    const auto use      = next.useIndex;
    const auto garments = clothGarments();
    for (size_t i = 0; i < garments.size(); ++i)
        if (resource->skinBindings()[garments[i].skinBinding].hierarchyUseIndex == use)
            clothSurfaces[i].reset();
    occurrences[use] = std::move(next);
}

GtsModelInstanceStatus GtsModelInstance::sampleClip(GtsAnimationOccurrence next, double timeSeconds)
{
    const auto use = next.useIndex;
    try
    {
        next.clipBinding->seek(next.state, timeSeconds);
        next.blend.reset();
    }
    catch (const std::exception& error)
    {
        return failure("model.instance.playback", error.what(), use);
    }
    return commitPose(std::move(next));
}

GtsModelInstanceStatus GtsModelInstance::stop(uint32_t use)
{
    if (use >= occurrences.size())
        return failure("model.instance.hierarchy_use", "Invalid hierarchy use", use);
    auto next = occurrences[use];
    auto pose = evaluateGtsDefaultPose(next.hierarchy());
    if (!pose.succeeded())
        return failure("model.instance.default_pose", pose.diagnostics().front().message, use);
    ++next.seekVersion;
    next.clip.reset();
    next.blend.reset();
    next.clipBinding.reset();
    next.state      = {};
    next.state.pose = *pose.pose();
    return commitPose(std::move(next));
}

GtsModelInstanceStatus GtsModelInstance::updateAnimations(double deltaSeconds)
{
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0)
        return failure("model.instance.delta", "Animation delta must be finite and nonnegative");
    const auto playing = [](const GtsAnimationOccurrence& occurrence)
    {
        return occurrence.clipBinding && !occurrence.state.completed && occurrence.state.speed > 0;
    };
    if (deltaSeconds == 0 || std::ranges::none_of(occurrences, playing))
        return {};
    // Stage all occurrences; no new time/pose/palette becomes visible if any evaluation fails.
    auto next = occurrences;
    for (auto& occurrence : next)
    {
        if (!playing(occurrence))
            continue; // Default pose and palettes are already initialized.
        try
        {
            auto& blend = occurrence.blend;
            if (blend)
            {
                blend->elapsed += deltaSeconds;
                if (blend->elapsed >= blend->duration)
                    blend.reset();
            }
            const float weight = blend ? static_cast<float>(blend->elapsed / blend->duration) : 1;
            occurrence.clipBinding->advance(occurrence.state, deltaSeconds, blend ? &blend->source : nullptr, weight);
        }
        catch (const std::exception& error)
        {
            return failure("model.instance.playback", error.what(), occurrence.useIndex);
        }
        if (auto result = evaluatePalettes(occurrence); !result.succeeded())
            return result;
    }
    // Keep the occurrence array and its reference addresses stable.
    for (size_t index = 0; index < occurrences.size(); ++index)
        if (playing(occurrences[index]))
            publishPose(std::move(next[index]));
    return {};
}

GtsModelInstanceStatus GtsModelInstance::rebindMaterials(std::shared_ptr<const GtsRealizedModelMaterials> materials)
{
    if (!materials || !materials->belongsTo(*realized))
        return failure("model.instance.material_scope", "Foreign material set");
    if (materialSet->scopeToken().lock() != materials->scopeToken().lock())
        clearMaterialOverrides();
    materialSet = std::move(materials);
    return {};
}

bool GtsModelInstanceStatus::succeeded() const
{
    return diagnostics.empty();
}

const GtsModelHandle& GtsModelInstance::model() const
{
    return resource;
}

const std::shared_ptr<const GtsRealizedModel>& GtsModelInstance::geometry() const
{
    return realized;
}

const std::shared_ptr<const GtsRealizedModelMaterials>& GtsModelInstance::materials() const
{
    return materialSet;
}

std::span<const GtsAnimationOccurrence> GtsModelInstance::animationOccurrences() const
{
    return occurrences;
}

void GtsModelInstance::clearMaterialOverride()
{
    materialOverride.reset();
}

GtsModelInstance::~GtsModelInstance() = default;
