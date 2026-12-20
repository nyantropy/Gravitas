#include "ToolPreviewSceneSetup.h"
#include "RendererExecutionInputs.h"
#include "ECSWorld.h"
#include "IResourceProvider.h"
#include "CameraGpuComponent.h"
#include "CameraDescriptionComponent.h"
#include "CameraBindingLifecycle.h"
#include "CameraLifecycleSystem.h"
#include "CameraGpuSystem.h"
#include "CameraBindingSystem.h"
#include "ActiveCameraViewSystem.h"
#include "GtsStaticVertex.h"
namespace gts::tools
{
    void installPreviewCameraSystems(ECSWorld&                                      world,
                                     IResourceProvider&                             resources,
                                     const gts::rendering::RendererExecutionInputs& execution)
    {
        world.registerRemoveCallback<CameraGpuComponent>(
            [&resources](ECSWorld&, Entity, CameraGpuComponent& cameraGpu)
            {
                if (cameraGpu.viewID == 0)
                    return;

                resources.releaseCameraBuffer(cameraGpu.viewID);
                cameraGpu.viewID = 0;
            });
        world.registerAddCallback<CameraDescriptionComponent>(
            [](ECSWorld& world, Entity entity, CameraDescriptionComponent&)
            {
                gts::rendering::queueCameraRefresh(world, entity);
            });
        world.registerRemoveCallback<CameraDescriptionComponent>(
            [](ECSWorld& world, Entity entity, CameraDescriptionComponent&)
            {
                gts::rendering::queueCameraCleanup(world, entity);
            });

        world.addControllerSystem<CameraLifecycleSystem>(execution.camera);
        world.addControllerSystem<CameraGpuSystem>(execution.camera);
        world.addControllerSystem<CameraBindingSystem>(execution.camera);
        world.addControllerSystem<ActiveCameraViewSystem>(execution.camera);
    }
    void appendPreviewGridLine(std::vector<GtsStaticVertex>& vertices,
                               std::vector<uint32_t>&        indices,
                               glm::vec3                     a,
                               glm::vec3                     b,
                               float                         thickness,
                               glm::vec3                     color)
    {
        glm::vec3 direction = b - a;
        if (glm::dot(direction, direction) <= 0.000001f)
            return;
        direction        = glm::normalize(direction);
        glm::vec3 normal = glm::normalize(glm::cross(direction, glm::vec3(0.0f, 1.0f, 0.0f)));
        normal *= thickness * 0.5f;

        const uint32_t base = static_cast<uint32_t>(vertices.size());
        vertices.push_back({.pos = a - normal, .color = glm::vec4(color, 1.0f), .texCoord = {0.0f, 0.0f}});
        vertices.push_back({.pos = a + normal, .color = glm::vec4(color, 1.0f), .texCoord = {1.0f, 0.0f}});
        vertices.push_back({.pos = b - normal, .color = glm::vec4(color, 1.0f), .texCoord = {0.0f, 1.0f}});
        vertices.push_back({.pos = b + normal, .color = glm::vec4(color, 1.0f), .texCoord = {1.0f, 1.0f}});
        indices.insert(indices.end(), {base, base + 2, base + 1, base + 1, base + 2, base + 3});
    }
} // namespace gts::tools
