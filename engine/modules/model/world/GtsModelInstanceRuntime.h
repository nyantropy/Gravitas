#pragma once

#include "GtsModelInstance.h"

class ECSWorld;
class IResourceProvider;
class GtsModelRealizationCache;

struct GtsModelInstanceCreationResult
{
    std::unique_ptr<GtsModelInstance> instance;
    std::vector<GtsModelDiagnostic>   diagnostics;
    bool                              succeeded() const;
};

// World-owned creation facade, not an instance registry. It retains no mutable instances.
// Engine realization cache and resource provider must outlive the world service.
class GtsModelInstanceRuntime
{
    public:
    GtsModelInstanceRuntime(const GtsModelInstanceRuntime&)                                = delete;
    GtsModelInstanceRuntime&                     operator=(const GtsModelInstanceRuntime&) = delete;
    [[nodiscard]] GtsModelInstanceCreationResult create(GtsModelHandle model);
    [[nodiscard]] GtsModelInstanceStatus         rebindMaterials(GtsModelInstance& instance);

    private:
    friend GtsModelInstanceRuntime&
    modelInstances(ECSWorld& world, GtsModelRealizationCache& geometry, IResourceProvider* resources);
    GtsModelInstanceRuntime(ECSWorld& world, GtsModelRealizationCache& geometry, IResourceProvider* resources);
    ECSWorld&                 world;
    GtsModelRealizationCache& geometry;
    IResourceProvider*        resources;
};

// Configure once during world setup; later entity creation uses modelInstances(world).create(handle).
GtsModelInstanceRuntime& modelInstances(ECSWorld& world);
