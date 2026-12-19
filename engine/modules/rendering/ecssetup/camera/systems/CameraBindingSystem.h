#pragma once

#include "ECSControllerSystem.h"

// Controller system — camera resource lifetime only, no matrix math.
// Matrix calculations can be found in the CameraGpuSystem.
// CameraGpuComponent must already exist when this system runs.
class CameraBindingSystem : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;
};
