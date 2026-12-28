#pragma once

struct EcsControllerContext;

class ECSWorld;
class GtsModelInstanceRuntime;
class IResourceProvider;
class GtsModelRegistry;
class GtsModelRealizationCache;

namespace gts::model
{
    // Constructed by the host from dependencies that outlive scene and preview worlds.
    struct ModelWorldInstaller
    {
        GtsModelRealizationCache& geometry;
        IResourceProvider*        resources;

        GtsModelInstanceRuntime& install(ECSWorld& world) const;
    };

    struct ModelControllerContext
    {
        GtsModelRegistry*          models    = nullptr;
        const ModelWorldInstaller* installer = nullptr;
    };

    const ModelControllerContext& controllerContext(const EcsControllerContext& ctx);
    ModelControllerContext&       controllerContext(EcsControllerContext& ctx);
} // namespace gts::model
