#pragma once

#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

#include "ECSWorld.h"
#include "EcsSimulationContext.h"
#include "EcsControllerContext.h"
#include "GtsSceneTransitionData.h"

// Override this class to define a reusable engine scene in terms of entities,
// components, and engine systems.
class GtsScene
{
    protected:
    ECSWorld ecsWorld;

    void resetSceneWorld();

    public:
    virtual ~GtsScene();

    // Called once whenever the scene is loaded.
    virtual void onLoad(EcsControllerContext& ctx, const GtsSceneTransitionData* data = nullptr) = 0;

    // Called once per simulation tick at the fixed tick rate.
    // Deterministic scene simulation goes here.
    virtual void onUpdateSimulation(const EcsSimulationContext& ctx) = 0;

    // Called once per rendered frame regardless of tick rate.
    // Input processing, visual updates, and rendering prep go here.
    virtual void onUpdateControllers(const EcsControllerContext& ctx);

    virtual void onUnload(EcsControllerContext& /*ctx*/);

    void unload(EcsControllerContext& ctx);

    ECSWorld& getWorld();

    bool markSceneFeatureInstalled(const std::string& featureId);

    void registerSceneResetHook(std::function<void(ECSWorld&)> hook);

    // One scene-owned resource per exact, unqualified object type. No base-type
    // matching or implicit creation. Duplicate creation throws before construction.
    template <typename Resource, typename... Args> Resource& createSceneResource(Args&&... args)
    {
        if (findSceneResource<Resource>() != nullptr)
            throw std::logic_error("Scene resource already exists");

        auto      resource = std::make_unique<Resource>(std::forward<Args>(args)...);
        Resource& result   = *resource;
        sceneResources.push_back(SceneResource{std::type_index(typeid(Resource)),
                                               SceneResourcePointer(resource.release(),
                                                                    [](void* pointer)
                                                                    {
                                                                        delete static_cast<Resource*>(pointer);
                                                                    })});
        return result;
    }

    // Borrowed access lasts until scene reset/destruction. Clearing only the ECS
    // world does not release scene resources. Missing lookup returns nullptr.
    template <typename Resource> Resource* findSceneResource()
    {
        return const_cast<Resource*>(std::as_const(*this).findSceneResource<Resource>());
    }

    template <typename Resource> const Resource* findSceneResource() const
    {
        static_assert(std::is_object_v<Resource> && !std::is_array_v<Resource> &&
                          std::is_same_v<Resource, std::remove_cv_t<Resource>>,
                      "Scene resource types must be unqualified, non-array object types");
        for (const SceneResource& entry : sceneResources)
        {
            if (entry.type == std::type_index(typeid(Resource)))
                return static_cast<const Resource*>(entry.resource.get());
        }
        return nullptr;
    }

    template <typename Resource> Resource& requireSceneResource()
    {
        return const_cast<Resource&>(std::as_const(*this).requireSceneResource<Resource>());
    }

    template <typename Resource> const Resource& requireSceneResource() const
    {
        const Resource* resource = findSceneResource<Resource>();
        if (resource == nullptr)
            throw std::logic_error("Required scene resource is missing");
        return *resource;
    }

    private:
    using SceneResourcePointer = std::unique_ptr<void, void (*)(void*)>;

    struct SceneResource
    {
        std::type_index      type;
        SceneResourcePointer resource;
    };

    std::vector<SceneResource>                  sceneResources;
    std::vector<std::function<void(ECSWorld&)>> resetHooks;
    std::unordered_set<std::string>             installedSceneFeatures;

    void clearSceneResources();
};
