#include "GtsScene.h"

void GtsScene::resetSceneWorld()
{
    for (const auto& hook : resetHooks)
        hook(ecsWorld);

    ecsWorld.clear();
    clearSceneResources();
    installedSceneFeatures.clear();
    resetHooks.clear();
}

GtsScene::~GtsScene()
{
    ecsWorld.clear();
    clearSceneResources();
}

void GtsScene::onUpdateControllers(const EcsControllerContext& ctx) {}

void GtsScene::onUnload(EcsControllerContext& /*ctx*/) {}

void GtsScene::unload(EcsControllerContext& ctx)
{
    onUnload(ctx);
    resetSceneWorld();
}

ECSWorld& GtsScene::getWorld()
{
    return ecsWorld;
}

bool GtsScene::markSceneFeatureInstalled(const std::string& featureId)
{
    return installedSceneFeatures.insert(featureId).second;
}

void GtsScene::registerSceneResetHook(std::function<void(ECSWorld&)> hook)
{
    resetHooks.push_back(std::move(hook));
}

void GtsScene::clearSceneResources()
{
    for (SceneResource& sceneResource : sceneResources)
        sceneResource.resource.reset();
    sceneResources.clear();
}
