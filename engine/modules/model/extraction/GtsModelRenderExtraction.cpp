#include "GtsModelRenderExtraction.h"
#include "MaterialRuntimeAccess.h"
#include "GtsModelResource.h"
#include "GtsRealizedModel.h"
#include "GtsRealizedModelMaterials.h"
#include "GtsSkinPalette.h"
#include "GtsAnimationPose.h"
#include "GtsModelValidationMath.h"
#include <algorithm>
#include <span>
#include <optional>
#include <unordered_map>
#include <stdexcept>

GtsModelExtractionResult extractModelRenderState(std::shared_ptr<const GtsModelInstance> instance,
                                                 const glm::mat4&                        worldTransform,
                                                 gts::rendering::MaterialRuntime&        materials,
                                                 IResourceProvider*                      resources)
{
    GtsModelExtractionResult result;
    std::string              context = "model instance";
    std::optional<uint32_t>  currentOccurrence;
    try
    {
        if (!instance || !instance->model() || !instance->geometry())
            throw std::runtime_error("Invalid model instance");
        context = instance->model()->identityPath().string();
        if (!instance->worldMaterialsValid())
            throw std::runtime_error(
                "Invalid or expired instance materials; clear a destroyed override or rebind after runtime reset");
        if (instance->materials()->scopeToken().lock() != materials.lifetimeToken().lock())
            throw std::runtime_error("Material runtime belongs to another world");
        const auto& model = instance->geometry();
        if (const auto* error = std::get_if<std::string>(&model->authoredNodeTransforms))
            throw std::runtime_error(*error);
        const auto& transforms = std::get<std::vector<glm::mat4>>(model->authoredNodeTransforms);
        std::unordered_map<uint32_t, std::shared_ptr<const GtsSkinPalette>> palettes;
        std::unordered_map<MaterialInstanceHandle, MaterialFrameState>      materialStates;
        for (uint32_t index = 0; index < model->occurrences.size(); ++index)
        {
            const auto& occurrence = model->occurrences[index];
            currentOccurrence      = index;
            if (occurrence.geometryIndex >= model->geometry.size() || occurrence.modelNodeIndex >= transforms.size())
                throw std::runtime_error("Invalid occurrence geometry/node reference");
            auto geometry =
                std::shared_ptr<const GtsRealizedGeometry>(model, &model->geometry[occurrence.geometryIndex]);
            const auto styles = std::span(instance->partStyles);
            const auto parts = styles.empty() ? styles : styles.subspan(occurrence.firstPart, geometry->primitives().size());
            if (!parts.empty() && std::ranges::none_of(parts, &gts::assets::PartStyle::visible))
                continue;
            const bool                            skinned = geometry->profile() == GtsGeometryProfile::Skinned;
            const auto* pose = occurrence.poseNodeIndex
                                   ? &instance->occurrences.at(occurrence.hierarchyUseIndex.value()).pose()
                                   : nullptr;
            std::shared_ptr<const std::vector<float>> weights;
            const auto                                targets = geometry->morphTargets();
            if (!targets.empty())
            {
                if (!pose)
                    throw std::runtime_error("Morph geometry requires a mapped pose node");
                const auto& sample = pose->morphWeights.at(*occurrence.poseNodeIndex);
                if (sample.size() != targets.size())
                    throw std::runtime_error("Pose weight count does not match mesh targets");
                weights = std::make_shared<const std::vector<float>>(sample);
            }
            std::shared_ptr<const GtsSkinPalette> palette;
            auto                                  worldFromGeometry = worldTransform;
            if (skinned)
            {
                if (!occurrence.skinBindingIndex || !occurrence.hierarchyUseIndex || !geometry->skinnedMesh())
                    throw std::runtime_error("Skinned profile is missing its binding/hierarchy association");
                const auto* current = instance->palette(*occurrence.skinBindingIndex);
                if (!current)
                    throw std::runtime_error("Missing CPU palette for binding " +
                                             std::to_string(*occurrence.skinBindingIndex));
                auto& snapshot = palettes[*occurrence.skinBindingIndex];
                if (!snapshot)
                    snapshot = std::make_shared<const GtsSkinPalette>(*current);
                palette = snapshot;
            }
            else if (occurrence.skinBindingIndex)
                throw std::runtime_error("Rigid geometry has an unexpected skin binding");
            else if (pose)
                worldFromGeometry *= pose->modelTransforms.at(*occurrence.poseNodeIndex);
            else
                worldFromGeometry *= transforms[occurrence.modelNodeIndex];
            if (!gts::model::validation_detail::hasFiniteElements(worldFromGeometry))
                throw std::runtime_error("Non-finite object placement");
            const auto cloth = occurrence.garmentIndex ? instance->clothSurfaces.at(*occurrence.garmentIndex) : nullptr;
            for (uint32_t primitive = 0; primitive < geometry->primitives().size(); ++primitive)
            {
                const auto style = parts.empty() ? gts::assets::PartStyle{} : parts[primitive];
                if (!style.visible)
                    continue;
                const auto handle = instance->materialFor(index, primitive);
                if (!handle.valid())
                    throw std::runtime_error("Invalid material for primitive " + std::to_string(primitive));
                auto found = materialStates.find(handle);
                if (found == materialStates.end())
                {
                    // Use the ordinary runtime synchronization, including role-specific texture fallbacks.
                    gts::rendering::MaterialRuntimeAccess::synchronizeGpuState(materials, handle, resources);
                    const auto* gpuState = resources != nullptr
                                               ? gts::rendering::MaterialRuntimeAccess::getGpuState(materials, handle)
                                               : nullptr;
                    if (resources != nullptr && gpuState == nullptr)
                        throw std::runtime_error("Material synchronization produced no runtime state");
                    const auto state = resources ? makeMaterialFrameState(*gpuState) : materials.frameState(handle);
                    found            = materialStates.emplace(handle, state).first;
                }
                GtsModelDraw draw{.occurrenceOwner   = instance,
                                  .occurrenceIndex   = index,
                                  .geometry          = geometry,
                                  .primitiveIndex    = primitive,
                                  .material          = found->second,
                                  .worldFromGeometry = worldFromGeometry,
                                  .morphWeights      = weights,
                                  .colorSource       = style.source};
                if (skinned)
                    result.frame.skinnedDraws.push_back(
                        {std::move(draw), *occurrence.skinBindingIndex, palette, cloth});
                else
                    result.frame.staticDraws.push_back(std::move(draw));
            }
        }
    }
    catch (const std::exception& error)
    {
        result.frame = {};
        if (currentOccurrence)
        {
            const auto& occurrence = instance->geometry()->occurrences[*currentOccurrence];
            context += " occurrence " + std::to_string(*currentOccurrence) + " node " +
                       std::to_string(occurrence.modelNodeIndex) + " geometry " +
                       std::to_string(occurrence.geometryIndex);
        }
        result.diagnostics.push_back(
            {GtsModelDiagnosticSeverity::Error, "model.render.extraction", error.what(), context});
    }
    return result;
}

bool GtsModelExtractionResult::succeeded() const
{
    return diagnostics.empty();
}
