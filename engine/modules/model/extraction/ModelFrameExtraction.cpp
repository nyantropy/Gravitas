#include "ModelFrameExtraction.h"

#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "ECSWorld.h"
#include "ModelInstanceComponent.h"
#include "HiddenVisualComponent.h"
#include "WorldTransformComponent.h"
#include "GtsModelRenderExtraction.h"
#include "GtsRealizedGeometry.h"
#include "GtsSkinPalette.h"

namespace
{
    std::span<const float> morphWeights(const GtsModelDraw& draw)
    {
        return draw.morphWeights ? std::span<const float>(*draw.morphWeights) : std::span<const float>{};
    }
} // namespace

gts::rendering::AssetBounds modelWorldBounds(const GtsModelDraw& draw)
{
    return draw.geometry->worldBounds(draw.worldFromGeometry, {}, morphWeights(draw));
}

gts::rendering::AssetBounds modelWorldBounds(const GtsSkinnedDraw& draw)
{
    return draw.geometry->worldBounds(
        draw.worldFromGeometry, draw.palette->matrices, morphWeights(draw), draw.cloth ? &draw.cloth->bounds : nullptr);
}

GtsModelFrameData
extractModelFrame(ECSWorld& world, view_id_type camera, IResourceProvider* resources, const glm::mat4& view)
{
    GtsModelFrameData frame;
    frame.cameraViewID = camera;
    world.forEach<ModelInstanceComponent, WorldTransformComponent>(
        [&](Entity entity, const ModelInstanceComponent& model, const WorldTransformComponent& transform)
        {
            if (world.hasComponent<gts::rendering::HiddenVisualComponent>(entity))
                return;
            auto result = extractModelRenderState(
                model.instance, transform.matrix, gts::rendering::materialRuntime(world), resources);
            if (!result.succeeded())
            {
                const auto& diagnostic = result.diagnostics.front();
                throw std::runtime_error("Entity " + std::to_string(entity.id) + " " + diagnostic.location + ": " +
                                         diagnostic.message);
            }
            for (auto& draw : result.frame.staticDraws)
            {
                draw.tint          = model.tint;
                const auto& bounds = draw.geometry->bounds();
                draw.cameraDepth = -(view * draw.worldFromGeometry * glm::vec4((bounds.min + bounds.max) * 0.5f, 1)).z;
                frame.staticDraws.push_back(std::move(draw));
            }
            for (auto& draw : result.frame.skinnedDraws)
            {
                draw.tint = model.tint;
                frame.skinnedDraws.push_back(std::move(draw));
            }
        });
    return frame;
}
