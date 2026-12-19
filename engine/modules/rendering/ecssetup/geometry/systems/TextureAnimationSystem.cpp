#include "TextureAnimationSystem.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "ECSWorld.h"
#include "RenderDirtyComponent.h"
#include "RenderGpuComponent.h"
#include "RenderInvalidationLifecycle.h"
#include "TextureAnimationComponent.h"
#include "TextureAnimationRuntimeComponent.h"
#include "TimeContext.h"

namespace
{
    glm::vec2 wrapUv(const glm::vec2& value)
    {
        return {value.x - std::floor(value.x), value.y - std::floor(value.y)};
    }

    void applyUvTransform(const EcsControllerContext& ctx,
                          Entity                      entity,
                          RenderGpuComponent&         renderGpu,
                          RenderDirtyComponent&       dirty,
                          const glm::vec4&            uvTransform)
    {
        if (renderGpu.uvTransform == uvTransform && !dirty.objectDataDirty)
            return;

        renderGpu.uvTransform = uvTransform;
        dirty.objectDataDirty = true;
        gts::rendering::queueRenderSnapshotDirty(ctx.world, entity);
    }
} // namespace

void TextureAnimationSystem::update(const EcsControllerContext& ctx)
{
    if (ctx.time == nullptr)
        return;

    ctx.world
        .forEach<TextureAnimationComponent, TextureAnimationRuntimeComponent, RenderGpuComponent, RenderDirtyComponent>(
            [&](Entity                            entity,
                const TextureAnimationComponent&  animation,
                TextureAnimationRuntimeComponent& runtime,
                RenderGpuComponent&               renderGpu,
                RenderDirtyComponent&             dirty)
            {
                if (renderGpu.objectSSBOSlot == RENDERABLE_SLOT_UNALLOCATED || !renderGpu.readyToRender)
                    return;

                const TextureAnimationComponent& last = runtime.lastDescriptor;
                const bool                       descriptorChanged =
                    !runtime.hasLastDescriptor || animation.enabled != last.enabled || animation.mode != last.mode ||
                    animation.timeMode != last.timeMode || animation.uvScale != last.uvScale ||
                    animation.uvOffset != last.uvOffset || animation.scrollSpeed != last.scrollSpeed ||
                    animation.columns != last.columns || animation.rows != last.rows ||
                    animation.frameCount != last.frameCount || animation.frameRate != last.frameRate ||
                    animation.loop != last.loop || animation.phaseSeconds != last.phaseSeconds;
                if (descriptorChanged)
                {
                    runtime.elapsedSeconds    = 0.0f;
                    runtime.lastDescriptor    = animation;
                    runtime.hasLastDescriptor = true;
                }

                if (!animation.enabled)
                {
                    applyUvTransform(ctx, entity, renderGpu, dirty, {1.0f, 1.0f, 0.0f, 0.0f});
                    runtime.elapsedSeconds = 0.0f;
                    return;
                }

                float deltaSeconds = std::max(0.0f, ctx.time->unscaledDeltaTime);
                if (animation.timeMode != TextureAnimationTimeMode::Unscaled)
                {
                    if (ctx.time->deltaTime <= 0.0f)
                        deltaSeconds = 0.0f;
                    else
                        deltaSeconds *= std::max(0.0f, ctx.time->timeScale);
                }
                runtime.elapsedSeconds += deltaSeconds;

                const float     time           = runtime.elapsedSeconds + animation.phaseSeconds;
                const glm::vec2 animatedOffset = animation.uvOffset + animation.scrollSpeed * time;
                glm::vec4       uvTransform;
                if (animation.mode == TextureAnimationMode::FlipbookAtlas)
                {
                    const uint32_t columns    = std::max(1u, animation.columns);
                    const uint32_t rows       = std::max(1u, animation.rows);
                    const uint32_t maxFrames  = columns * rows;
                    const uint32_t frameCount = std::clamp(animation.frameCount, 1u, maxFrames);
                    uint32_t       frame      = 0;
                    if (frameCount > 1 && animation.frameRate > 0.0f)
                    {
                        const float framePosition = time * animation.frameRate;
                        if (animation.loop)
                            frame = static_cast<uint32_t>(std::floor(framePosition)) % frameCount;
                        else
                            frame = std::min(static_cast<uint32_t>(std::floor(framePosition)), frameCount - 1u);
                    }
                    const uint32_t  column      = frame % columns;
                    const uint32_t  row         = frame / columns;
                    const glm::vec2 atlasScale  = {1.0f / static_cast<float>(columns), 1.0f / static_cast<float>(rows)};
                    const glm::vec2 cellOffset  = {static_cast<float>(column) * atlasScale.x,
                                                   static_cast<float>(row) * atlasScale.y};
                    const glm::vec2 localOffset = wrapUv(animatedOffset);
                    const glm::vec2 scale       = animation.uvScale * atlasScale;
                    const glm::vec2 offset      = cellOffset + localOffset * atlasScale;
                    uvTransform                 = {scale.x, scale.y, offset.x, offset.y};
                }
                else
                {
                    const glm::vec2 scale  = animation.uvScale;
                    const glm::vec2 offset = wrapUv(animatedOffset);
                    uvTransform            = {scale.x, scale.y, offset.x, offset.y};
                }
                applyUvTransform(ctx, entity, renderGpu, dirty, uvTransform);
            });
}
