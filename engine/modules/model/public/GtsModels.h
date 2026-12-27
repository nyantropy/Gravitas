#pragma once
#include "GtsModelRequest.h"
#include "GtsModelRequestResult.h"
#include "GtsModelClipReference.h"
#include "GtsModelInstanceRuntime.h"
#include "ModelInstanceComponent.h"
#include "GtsModelCloth.h"
#include <string_view>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>
class ECSWorld;
struct EcsControllerContext;
struct GtsAnimationHierarchy;

// Application boundary. Engine services retain definitions/realizations; entities own instances.
GtsModelRequestResult    requestGtsModel(const EcsControllerContext& context, const GtsModelRequest& request);
GtsModelRequestResult    requestGtsModel(const EcsControllerContext& context, const std::filesystem::path& path);
GtsModelInstanceRuntime& modelInstances(ECSWorld& world, const EcsControllerContext& context);
std::size_t              gtsModelHierarchyUseCount(const GtsModelHandle& model);

struct GtsModelClothView
{
    const GtsModelCloth&         surface;
    std::string_view             garmentName;
    uint32_t                     hierarchyUse;
    const GtsAnimationHierarchy& hierarchy;
};
std::vector<GtsModelClothView> listGtsModelCloth(const GtsModelHandle& model);
std::vector<GtsModelClipInfo> listGtsModelClips(const GtsModelHandle& model);
GtsModelClipLookupResult
findGtsModelClip(const GtsModelHandle& model, std::string_view name, std::optional<uint32_t> hierarchyUse = {});
