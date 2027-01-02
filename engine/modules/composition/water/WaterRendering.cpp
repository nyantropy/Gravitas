#include "Water.h"
#include "SceneComposition.h"
#include <limits>
#include <stdexcept>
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
        WaterGeometry prepared;
        const bool    rebuild = !previous || shape != previous->shape;
        if (rebuild)
            prepared = geometry(scale);
        realize(world, entity, catalog, scale, rebuild ? &prepared : nullptr, previous);
    }

    void Composition::rescaleWater(ECSWorld&                   world,
                                   Entity                      entity,
                                   const Node*                 node,
                                   const glm::mat4&            proposedWorld,
                                   const assets::AssetCatalog& catalog) const
    {
        struct Change
        {
            Entity        entity;
            const Water&  water;
            glm::vec3     scale;
            WaterGeometry geometry;
        };
        std::vector<Change> changes;
        const auto collect = [&](const auto& self, Entity current, const Node* source, const glm::mat4& pose) -> void
        {
            if (current == INVALID_ENTITY)
                throw std::runtime_error("Missing composition attachment during transform");
            if (const auto* water = source ? std::get_if<Water>(&source->source) : nullptr)
            {
                const auto before = transform::resolvedWorldMatrix(world, current);
                glm::vec3  scale, original;
                for (int i = 0; i < 3; ++i)
                {
                    scale[i]    = glm::length(glm::vec3(pose[i]));
                    original[i] = glm::length(glm::vec3(before[i]));
                }
                // A world-preserving reparent round-trips through float matrix decomposition.
                constexpr float roundoff = 8 * std::numeric_limits<float>::epsilon();
                if (glm::any(glm::greaterThan(glm::abs(scale - original), roundoff * original)))
                {
                    water->validate(catalog);
                    changes.push_back({current, *water, scale, water->geometry(scale)});
                }
            }
            const auto* link  = source ? std::get_if<PrefabReference>(&source->source) : nullptr;
            const auto& nodes = link ? link->definition->children : source ? source->children : children;
            for (const auto& child : nodes)
                self(self,
                     transform::findAttachment(world, current, child.name),
                     &child,
                     pose * child.local.getModelMatrix());
        };
        collect(collect, entity, node, proposedWorld);
        for (auto& change : changes)
            change.water.realize(world, change.entity, catalog, change.scale, &change.geometry, nullptr);
    }

    void Water::realize(ECSWorld&                   world,
                        Entity                      entity,
                        const assets::AssetCatalog& catalog,
                        glm::vec3                   scale,
                        WaterGeometry*              geometryData,
                        const Water*                previous) const
    {
        const auto*                          fall = std::get_if<Waterfall>(&shape);
        rendering::SurfaceMaterialDescriptor style;
        style.shaderFamily = MaterialShaderFamily::Water;
        style.texturePath  = catalog.resolve({assets::AssetKind::Texture, appearance.textureId}).path.generic_string();
        style.doubleSided  = fall != nullptr;
        style.water        = appearance.shading;
        style.baseColor    = appearance.tint;
        world.addComponent(entity, rendering::sharedSurfaceMaterialReference(world, style));
        if (geometryData)
        {
            publish(world, entity, std::move(geometryData->surface), geometryData->bounds);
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
            if (geometryData)
                publish(world, child, std::move(geometryData->fan), geometryData->bounds);
        }
        else if (fan != INVALID_ENTITY)
            world.destroyEntity(fan);
        if (!geometryData)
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
