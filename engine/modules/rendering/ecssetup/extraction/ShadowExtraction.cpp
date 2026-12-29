#include "ShadowExtraction.h"

#include <array>
#include <cstdint>

#include "ECSWorld.h"
#include "FrustumCuller.h"
#include "GlmConfig.h"
#include "LightingFrameData.h"
#include <algorithm>
#include "MeshGpuComponent.h"
#include "RenderCommand.h"
#include "RenderExtractionSnapshot.h"

namespace gts::rendering
{
    void extractShadowCasters(ECSWorld&                           world,
                              std::span<const RenderableSnapshot> renderables,
                              CameraUploadCommand&                camera,
                              const uint32_t                      slot)
    {
        // Match the face order and texture axes in pointShadowVisibility.
        static constexpr std::array<glm::vec3, 6> directions{
            {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}};
        static constexpr std::array<glm::vec3, 6> up{
            {{0, -1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, -1, 0}}};

        auto&      faces  = camera.shadowMaps[slot];
        const bool point  = slot != 0;
        const auto volume = point ? camera.lighting.pointShadowVolume(slot - 1) : glm::vec4(0.0f);
        if (point ? volume.w == 0.0f : camera.lighting.shadowSpot < 0)
        {
            faces.clear();
            return;
        }

        std::array<FrustumPlanes, 6> frustums;
        if (point)
        {
            const glm::vec3 center(volume);
            const auto      projection = glm::perspective(glm::half_pi<float>(), 1.0f, ShadowNearPlane, volume.w);
            faces.resize(directions.size());
            for (size_t i = 0; i < faces.size(); ++i)
                faces[i].viewProjection = projection * glm::lookAt(center, center + directions[i], up[i]);
        }
        else
        {
            faces.resize(1);
            faces.front().viewProjection = camera.lighting.shadowViewProjection;
        }
        for (size_t i = 0; i < faces.size(); ++i)
        {
            faces[i].casters.clear();
            frustums[i] = FrustumCuller::extractPlanesFromMatrix(faces[i].viewProjection);
        }

        // The player frustum may exclude an object whose shadow still crosses the view.
        for (const auto& renderable : renderables)
        {
            if (!renderable.castsShadow)
                continue;
            const auto& bounds = renderable.worldBounds;
            if (point && renderable.hasBounds)
            {
                const glm::vec3 center(volume);
                const auto      delta = glm::clamp(center, bounds.min, bounds.max) - center;
                if (glm::dot(delta, delta) > volume.w * volume.w)
                    continue;
            }
            for (size_t i = 0; i < faces.size(); ++i)
            {
                if (renderable.hasBounds && !FrustumCuller::isVisible(frustums[i], bounds.min, bounds.max))
                    continue;
                const auto& mesh = world.getComponent<MeshGpuComponent>(renderable.entity);
                ShadowCaster caster{renderable.meshID, renderable.objectSSBOSlot,
                                    mesh.boundDynamicGeometryVersion, renderable.modelMatrix, {}};
                const auto& styles = mesh.boundStaticMesh.partStyles;
                if (std::ranges::all_of(styles, &assets::PartStyle::visible))
                {
                    faces[i].casters.push_back(caster);
                    continue;
                }
                for (size_t part = 0; part < styles.size(); ++part)
                    if (styles[part].visible)
                    {
                        caster.submesh = part;
                        faces[i].casters.push_back(caster);
                    }
            }
        }
    }
} // namespace gts::rendering
