#include "Water.h"
#include "BoundsComponent.h"
#include "DynamicMeshComponent.h"
#include "ECSWorld.h"
#include "MaterialReferenceHelpers.h"
#include "ParticleEffectComponent.h"
#include "TransformComponent.h"
#include "TransformHierarchyHelpers.h"
#include <algorithm>
#include <utility>

namespace gts::scene
{
    namespace
    {
        void publish(ECSWorld& world, Entity entity, WaterMesh mesh, const assets::AssetManifestBounds& box)
        {
            if (world.hasComponent<DynamicMeshComponent>(entity))
            {
                auto& current    = world.getComponent<DynamicMeshComponent>(entity);
                current.vertices = std::move(mesh.vertices);
                current.indices  = std::move(mesh.indices);
                rendering::markDynamicMeshChanged(world, entity);
            }
            else
                world.addComponent(entity, DynamicMeshComponent{std::move(mesh.vertices), std::move(mesh.indices), 1});
            BoundsComponent bounds;
            bounds.min = box.min;
            bounds.max = box.max;
            world.addComponent(entity, bounds);
        }
    } // namespace
    void Water::apply(ECSWorld& world, Entity entity, const assets::AssetCatalog& catalog, const Water* previous) const
    {
        validate(catalog);
        const auto      frame = transform::resolvedWorldMatrix(world, entity);
        const glm::vec3 scale{
            glm::length(glm::vec3(frame[0])), glm::length(glm::vec3(frame[1])), glm::length(glm::vec3(frame[2]))};
        const auto*   fall    = std::get_if<Waterfall>(&shape);
        const bool    rebuild = !previous || shape != previous->shape;
        WaterGeometry geometryData;
        if (rebuild)
            geometryData = geometry(scale);

        rendering::SurfaceMaterialDescriptor style;
        style.shaderFamily = MaterialShaderFamily::Water;
        style.texturePath  = catalog.resolve({assets::AssetKind::Texture, appearance.textureId}).path.generic_string();
        style.doubleSided  = fall != nullptr;
        style.water        = appearance.shading;
        style.baseColor    = appearance.tint;
        world.addComponent(entity, rendering::sharedSurfaceMaterialReference(world, style));
        if (rebuild)
        {
            publish(world, entity, std::move(geometryData.surface), geometryData.bounds);
            world.addComponent(entity, WaterVisualComponent{entity});
        }
        else if (previous->appearance.shading.displacement != style.water.displacement)
        {
            auto&      bounds    = world.getComponent<BoundsComponent>(entity);
            const auto expansion = displacementBounds(scale) - previous->displacementBounds(scale);
            bounds.min -= expansion;
            bounds.max += expansion;
        }
        if (!fall)
            return;
        const auto fan = transform::findAttachment(world, entity, "@foam");
        if (fall->fan > 0)
        {
            const float strength = std::min((fall->lip.y - fall->landing.y) * scale.y / 6.f, 1.f) * fall->fan;
            style.baseColor      = {.27f, .76f, .78f, .9f};
            style.doubleSided    = false;
            style.water          = {.flowVelocity = {.65f, .02f},
                                    .displacement = .085f * strength,
                                    .turbulence   = .78f,
                                    .deepColor    = {.055f, .39f, .45f},
                                    .foam         = .8f};
            Entity child         = fan;
            if (child == INVALID_ENTITY)
            {
                child = world.createEntityWith(TransformComponent{}, WaterVisualComponent{entity});
                transform::attachOwnedChild(world, child, entity, "@foam");
            }
            world.addComponent(child, rendering::sharedSurfaceMaterialReference(world, style));
            if (rebuild)
                publish(world, child, std::move(geometryData.fan), geometryData.bounds);
        }
        else if (fan != INVALID_ENTITY)
            world.destroyEntity(fan);
        if (!rebuild)
            return;
        const auto old = transform::findAttachment(world, entity, "@spray");
        if (old != INVALID_ENTITY)
            world.destroyEntity(old);
        if (!fall->sprayId.empty() && fall->spray > 0)
        {
            ParticleEffectComponent spray{
                catalog.resolve({assets::AssetKind::Particle, fall->sprayId}).path.generic_string()};
            spray.intensityScale = fall->spray;
            spray.preload(world);
            TransformComponent transform;
            transform.position = fall->landing + glm::vec3(0, .042f / scale.y, 0);
            transform.scale    = 1.f / scale;
            const auto child   = world.createEntityWith(transform, std::move(spray));
            transform::attachOwnedChild(world, child, entity, "@spray");
        }
    }
} // namespace gts::scene
