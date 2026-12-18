#pragma once

class EngineServiceRegistry;
class GtsScene;
class InputBindingRegistry;
struct EcsControllerContext;

class IEngineModule
{
    public:
    virtual ~IEngineModule();

    virtual const char* name() const = 0;

    virtual void registerInputBindings(InputBindingRegistry&);

    virtual void registerServices(EngineServiceRegistry&);
    virtual void unregisterServices(EngineServiceRegistry&);

    virtual void beforeSceneLoad(GtsScene&, EcsControllerContext&);
    virtual void afterSceneLoad(GtsScene&, EcsControllerContext&);
    virtual void beforeSceneUnload(GtsScene&, EcsControllerContext&);
    virtual void afterSceneUnload(EngineServiceRegistry&);
};
