#include "GtsModels.h"
#include "RenderingControllerContext.h"
#include "GtsModelControllerContext.h"
#include "GtsModelRegistry.h"
#include "GtsModelResource.h"
#include "GtsModelAsset.h"
#include "GtsModelInstanceInstallation.h"
#include "EcsControllerContext.h"
#include <stdexcept>

GtsModelRequestResult requestGtsModel(const EcsControllerContext& context, const GtsModelRequest& request)
{
    auto* const registry = gts::model::controllerContext(context).models;
    if (registry == nullptr)
        throw std::logic_error("Model requests require the engine model service");
    return registry->requestModel(request);
}
GtsModelRequestResult requestGtsModel(const EcsControllerContext& context, const std::filesystem::path& path)
{
    return requestGtsModel(context, GtsModelRequest{path});
}
GtsModelInstanceRuntime& modelInstances(ECSWorld& world, const EcsControllerContext& context)
{
    auto* const realizations = gts::model::controllerContext(context).modelRealizations;
    if (realizations == nullptr)
        throw std::logic_error("Model instances require the engine realization service");
    return modelInstances(world, *realizations, gts::rendering::controllerContext(context).resources);
}
std::size_t gtsModelHierarchyUseCount(const GtsModelHandle& model)
{
    return model ? model->hierarchyUses().size() : 0;
}
std::vector<GtsModelClothView> listGtsModelCloth(const GtsModelHandle& model)
{
    std::vector<GtsModelClothView> result;
    if (model && model->canonicalModel())
    {
        const auto& asset = *model->canonicalModel();
        for (const auto& cloth : asset.cloth)
        {
            const auto use = asset.skinBindings[cloth.skinBinding].hierarchyUseIndex;
            result.push_back({cloth, asset.nodes[cloth.garmentNode].name, use, *asset.hierarchyUses[use].hierarchy});
        }
    }
    return result;
}

std::vector<GtsModelClipInfo> listGtsModelClips(const GtsModelHandle& model)
{
    if (!model)
        return {};
    return model->listClips();
}
GtsModelClipLookupResult
findGtsModelClip(const GtsModelHandle& model, std::string_view name, std::optional<uint32_t> hierarchyUse)
{
    if (!model)
        return {{},
                {{GtsModelDiagnosticSeverity::Error, "model.clip.resource", "Clip lookup requires a model", "model"}}};
    return model->findClip(name, hierarchyUse);
}
