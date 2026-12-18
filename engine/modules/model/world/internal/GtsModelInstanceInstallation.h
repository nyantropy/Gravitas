#pragma once

class ECSWorld;
class GtsModelInstanceRuntime;
class GtsModelRealizationCache;
class IResourceProvider;

GtsModelInstanceRuntime&
modelInstances(ECSWorld& world, GtsModelRealizationCache& geometry, IResourceProvider* resources);
