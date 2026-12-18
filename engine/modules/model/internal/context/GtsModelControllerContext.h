#pragma once

struct EcsControllerContext;

class GtsModelRegistry;
class GtsModelRealizationCache;

namespace gts::model
{
    struct ModelControllerContext
    {
        GtsModelRegistry*         models            = nullptr;
        GtsModelRealizationCache* modelRealizations = nullptr;
    };

    const ModelControllerContext& controllerContext(const EcsControllerContext& ctx);
    ModelControllerContext&       controllerContext(EcsControllerContext& ctx);
} // namespace gts::model
