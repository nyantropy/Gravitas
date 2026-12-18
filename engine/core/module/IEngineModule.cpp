#include "IEngineModule.h"

IEngineModule::~IEngineModule() = default;

void IEngineModule::registerInputBindings(InputBindingRegistry&) {}

void IEngineModule::registerServices(EngineServiceRegistry&) {}

void IEngineModule::unregisterServices(EngineServiceRegistry&) {}

void IEngineModule::beforeSceneLoad(GtsScene&, EcsControllerContext&) {}

void IEngineModule::afterSceneLoad(GtsScene&, EcsControllerContext&) {}

void IEngineModule::beforeSceneUnload(GtsScene&, EcsControllerContext&) {}

void IEngineModule::afterSceneUnload(EngineServiceRegistry&) {}
