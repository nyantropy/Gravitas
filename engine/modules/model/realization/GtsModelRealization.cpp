#include "GtsModelRealization.h"

#include "GtsModelValidationMath.h"
#include <algorithm>
#include <utility>
#include <stdexcept>
#include <map>
#include <tuple>

#include "GtsModelResource.h"
#include "GtsModelAsset.h"
#include "GtsPreparedModelDefinition.h"
#include "GtsStaticMeshPreparation.h"
#include "GtsSkinnedMeshPreparation.h"

GtsModelRealizationResult realizeGtsModel(GtsModelHandle model)
{
    if (!model)
        return {nullptr,
                {{GtsModelDiagnosticSeverity::Error, "model.realization.missing", "Model handle is empty", {}}}};

    auto result   = std::make_shared<GtsRealizedModel>();
    result->model = model;
    std::vector<GtsModelDiagnostic> diagnostics;
    // First occurrence defines output order; ordered lookup is never used for traversal.
    using Key = std::tuple<uint32_t, std::optional<uint32_t>, std::optional<uint32_t>>;
    std::map<Key, uint32_t> definitions;
    const auto*             canonical = model->canonicalModel();
    const auto*             cooked    = model->preparedModel();
    std::map<uint32_t, uint32_t> garments;
    if (canonical && !canonical->cloth.empty())
    {
        std::vector<uint32_t> counts(canonical->skinBindings.size());
        for (const auto& garment : canonical->cloth)
        {
            garments.emplace(garment.garmentNode, result->cloth.size());
            auto& count   = counts[garment.skinBinding];
            auto& surface = result->cloth.emplace_back(count);
            count += static_cast<uint32_t>(garment.particles.size());
            for (const auto& binding : garment.bindings)
                if (binding.influence > 0)
                    surface.maxOffset = std::max(surface.maxOffset, glm::length(binding.offset));
        }
    }
    // Resolve the model-to-pose correspondence once, shared by every instance.
    std::map<uint32_t, std::pair<uint32_t, uint32_t>> poseNodes;
    const auto                                        uses = model->hierarchyUses();
    for (uint32_t use = 0; use < uses.size(); ++use)
    {
        const auto& mapping = uses[use].modelNodeIndices;
        for (uint32_t index = 0; index < mapping.size(); ++index)
        {
            const auto node = mapping[index];
            const auto& source = model->nodes()[node];
            if (!source.meshIndex)
                continue;
            if (source.skinBindingIndex && canonical->skinBindings[*source.skinBindingIndex].hierarchyUseIndex != use)
                continue;
            if (!poseNodes.emplace(node, std::pair{use, index}).second)
                return {nullptr,
                        {{GtsModelDiagnosticSeverity::Error,
                          "model.realization.ambiguous_pose",
                          "Mesh belongs to multiple animation hierarchies",
                          model->identityPath().string()}}};
        }
    }
    if (canonical)
        result->parts = canonical->appearanceParts(false);
    size_t firstPart = 0;
    for (uint32_t nodeIndex = 0; nodeIndex < model->nodes().size(); ++nodeIndex)
    {
        const auto& node = model->nodes()[nodeIndex];
        if (!node.meshIndex)
            continue;
        const auto meshIndex = *node.meshIndex;
        std::optional<uint32_t> garmentIndex;
        if (const auto found = garments.find(nodeIndex); found != garments.end())
            garmentIndex = found->second;
        const Key  key{meshIndex, node.skinBindingIndex, garmentIndex};
        auto       found = definitions.find(key);
        if (found == definitions.end())
        {
            const auto context =
                model->identityPath().string() + ": nodes[" + std::to_string(nodeIndex) + "] '" + node.name +
                "', meshes[" + std::to_string(meshIndex) + "]" +
                (node.skinBindingIndex ? ", skinBindings[" + std::to_string(*node.skinBindingIndex) + "]" : "");
            const auto appendDiagnostics = [&](const auto& preparation)
            {
                for (auto message : preparation.diagnostics())
                {
                    message.location = context + ": " + message.location;
                    diagnostics.push_back(std::move(message));
                }
            };
            if (canonical)
            {
                if (node.skinBindingIndex)
                {
                    const auto prepared = prepareGtsSkinnedMesh(
                        canonical->meshes[meshIndex], canonical->skinBindings[*node.skinBindingIndex].binding);
                    appendDiagnostics(prepared);
                    if (!prepared.succeeded())
                        return {nullptr, std::move(diagnostics)};
                    result->geometry.emplace_back(std::make_shared<const GtsPreparedSkinnedMesh>(*prepared.mesh()));
                }
                else
                {
                    const auto prepared = prepareGtsStaticMesh(canonical->meshes[meshIndex]);
                    appendDiagnostics(prepared);
                    if (!prepared.succeeded())
                        return {nullptr, std::move(diagnostics)};
                    result->geometry.emplace_back(std::make_shared<const GtsPreparedStaticMesh>(*prepared.mesh()));
                }
            }
            else
            {
                // Aliasing shared ownership keeps the original cooked arrays alive, without copying.
                result->geometry.emplace_back(
                    std::shared_ptr<const gts::rendering::MeshAssetData>(model, &cooked->mesh),
                    cooked->referenceDirectory);
            }
            found = definitions.emplace(key, static_cast<uint32_t>(result->geometry.size() - 1)).first;
        }
        GtsRealizedModelOccurrence occurrence{nodeIndex, found->second, node.skinBindingIndex, {}, {}, garmentIndex};
        if (const auto pose = poseNodes.find(nodeIndex); pose != poseNodes.end())
        {
            occurrence.hierarchyUseIndex = pose->second.first;
            occurrence.poseNodeIndex     = pose->second.second;
        }
        else if (node.skinBindingIndex)
            occurrence.hierarchyUseIndex = canonical->skinBindings[*node.skinBindingIndex].hierarchyUseIndex;
        occurrence.firstPart = firstPart;
        firstPart += result->geometry[occurrence.geometryIndex].primitives().size();
        result->occurrences.push_back(occurrence);
    }
    if (result->occurrences.empty())
        return {nullptr,
                {{GtsModelDiagnosticSeverity::Error,
                  "model.realization.empty",
                  "Model has no mesh occurrences",
                  model->identityPath().string()}}};
    try
    {

        const auto             nodes = model->nodes();
        std::vector<glm::mat4> transforms(nodes.size(), glm::mat4(1));
        std::vector<bool>      visited(nodes.size());
        struct Pending
        {
            uint32_t  node;
            glm::mat4 parent;
        };
        std::vector<Pending> pending;
        for (auto root : model->rootNodes())
            pending.push_back({root, glm::mat4(1)});
        while (!pending.empty())
        {
            const auto item = pending.back();
            pending.pop_back();
            if (item.node >= nodes.size() || visited[item.node])
                throw std::runtime_error("Invalid model hierarchy at node " + std::to_string(item.node));
            visited[item.node]    = true;
            transforms[item.node] = item.parent * nodes[item.node].localTransform;
            if (!gts::model::validation_detail::hasFiniteElements(transforms[item.node]))
                throw std::runtime_error("Non-finite model transform at node " + std::to_string(item.node));
            for (auto child : nodes[item.node].children)
                pending.push_back({child, transforms[item.node]});
        }
        for (uint32_t i = 0; i < nodes.size(); ++i)
            if (!visited[i])
                throw std::runtime_error("Unreachable model node " + std::to_string(i));
        result->authoredNodeTransforms = std::move(transforms);
    }
    catch (const std::runtime_error& error)
    {
        result->authoredNodeTransforms = std::string(error.what());
    }
    return {std::move(result), std::move(diagnostics)};
}

bool GtsModelRealizationResult::succeeded() const
{
    return static_cast<bool>(realized);
}

const std::shared_ptr<const GtsRealizedModel>& GtsModelRealizationResult::model() const
{
    return realized;
}

const std::vector<GtsModelDiagnostic>& GtsModelRealizationResult::diagnostics() const
{
    return messages;
}

GtsModelRealizationResult::GtsModelRealizationResult(std::shared_ptr<const GtsRealizedModel> model,
                                                     std::vector<GtsModelDiagnostic>         diagnostics)
    : realized(std::move(model)), messages(std::move(diagnostics))
{
}
