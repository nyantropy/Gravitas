#include "GtsModelInstanceRuntime.h"
#include "ECSWorld.h"
#include "GtsModelMaterialRealization.h"
#include "GtsModelRealizationCache.h"
#include "GtsModelInstanceInstallation.h"
#include <stdexcept>
#include <utility>

bool GtsModelInstanceCreationResult::succeeded() const
{
    return static_cast<bool>(instance);
}

GtsModelInstanceRuntime::GtsModelInstanceRuntime(ECSWorld&                 world,
                                                 GtsModelRealizationCache& geometry,
                                                 IResourceProvider* const  resources)
    : world(world), geometry(geometry), resources(resources)
{
}

GtsModelInstanceCreationResult GtsModelInstanceRuntime::create(GtsModelHandle model)
{
    GtsModelInstanceCreationResult result;
    try
    {
        auto prepared      = geometry.realize(model);
        result.diagnostics = prepared.diagnostics();
        if (!prepared.succeeded())
            return result;
        auto materials = modelMaterialRealization(world, resources).realize(prepared.model());
        result.diagnostics.insert(result.diagnostics.end(), materials.diagnostics.begin(), materials.diagnostics.end());
        if (!materials.succeeded())
            return result;
        auto instance = std::unique_ptr<GtsModelInstance>(
            new GtsModelInstance(std::move(model), prepared.model(), materials.materials));
        auto initialized = instance->initialize();
        result.diagnostics.insert(
            result.diagnostics.end(), initialized.diagnostics.begin(), initialized.diagnostics.end());
        if (initialized.succeeded())
            result.instance = std::move(instance);
    }
    catch (const std::exception& error)
    {
        result.diagnostics.push_back(
            {GtsModelDiagnosticSeverity::Error, "model.instance.creation", error.what(), "model instance"});
    }
    return result;
}

namespace
{
    struct GtsModelInstanceRuntimeComponent
    {
        // ECS archetypes copy components during structural migration; this keeps service identity stable.
        std::shared_ptr<GtsModelInstanceRuntime> runtime;
    };
} // namespace
GtsModelInstanceRuntime&
modelInstances(ECSWorld& world, GtsModelRealizationCache& geometry, IResourceProvider* resources)
{
    if (!world.hasAny<GtsModelInstanceRuntimeComponent>())
        world.createSingleton<GtsModelInstanceRuntimeComponent>();
    auto& service = world.getSingleton<GtsModelInstanceRuntimeComponent>();
    if (service.runtime && (&service.runtime->geometry != &geometry || service.runtime->resources != resources))
        throw std::logic_error("Model instance service is already configured for this world");
    if (!service.runtime)
    {
        service.runtime =
            std::shared_ptr<GtsModelInstanceRuntime>(new GtsModelInstanceRuntime(world, geometry, resources));
    }
    return *service.runtime;
}
GtsModelInstanceRuntime& modelInstances(ECSWorld& world)
{
    if (!world.hasAny<GtsModelInstanceRuntimeComponent>())
        throw std::logic_error("Configure the model instance service during world setup first");
    const auto& runtime = world.getSingleton<GtsModelInstanceRuntimeComponent>().runtime;
    if (!runtime)
        throw std::logic_error("Configure the model instance service during world setup first");
    return *runtime;
}

GtsModelInstanceStatus GtsModelInstanceRuntime::rebindMaterials(GtsModelInstance& instance)
{
    try
    {
        const auto materials = modelMaterialRealization(world, resources).realize(instance.realized);
        if (!materials.succeeded())
            return {materials.diagnostics};
        auto result = instance.rebindMaterials(materials.materials);
        result.diagnostics.insert(
            result.diagnostics.begin(), materials.diagnostics.begin(), materials.diagnostics.end());
        return result;
    }
    catch (const std::exception& error)
    {
        return {
            {{GtsModelDiagnosticSeverity::Error, "model.instance.material_rebind", error.what(), "model instance"}}};
    }
}
