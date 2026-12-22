#pragma once

#include "ECSControllerSystem.h"

class ECSWorld;
struct CameraGpuComponent;

class ActiveCameraViewSystem : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;
    static void                      publish(ECSWorld& world);
    static const CameraGpuComponent* activeCamera(const ECSWorld& world);
};
