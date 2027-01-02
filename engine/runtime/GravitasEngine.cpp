#include "GravitasEngine.h"
#include "RuntimeAssetPolicy.h"
#include "internal/GravitasEngineImpl.h"
#include <memory>
#include <utility>

GravitasEngine::GravitasEngine(EngineConfig config)
{
    gts::assets::runtimeSourceAssetPolicy();
    impl = std::make_unique<Impl>(std::move(config));
}

GravitasEngine::~GravitasEngine() = default;

void GravitasEngine::registerScene(std::string name, SceneFactory factory, RegisteredSceneInfo info)
{
    impl->sceneManager.registerScene(std::move(name), std::move(factory), std::move(info));
}

bool GravitasEngine::setActiveScene(std::string name, std::unique_ptr<GtsSceneTransitionData> data)
{
    return impl->switchScene(std::move(name), data.get());
}

void GravitasEngine::applyToolLaunchPreset(const gts::tools::ToolLaunchPreset& preset)
{
    impl->applyToolLaunchPreset(preset);
}

void GravitasEngine::start()
{
    impl->start();
}
