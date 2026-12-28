#pragma once

#include "ECSControllerSystem.h"

class IResourceProvider;

// Controller system — camera resource lifetime only, no matrix math.
// Matrix calculations can be found in the CameraGpuSystem.
// CameraGpuComponent must already exist when this system runs.
class CameraBindingSystem : public ECSControllerSystem
{
    public:
    explicit CameraBindingSystem(IResourceProvider& resources);
    void update(const EcsControllerContext& ctx) override;

    private:
    IResourceProvider& resources;
};
