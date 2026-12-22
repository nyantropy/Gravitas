#include "VisualAsset.h"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>

#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "GtsModels.h"
#include "MaterialRuntime.h"
#include "RuntimeAssetPolicy.h"
#include "TransformComponent.h"

namespace gts::rendering
{
    namespace
    {
        std::string resourceAssetPath(const std::string& logicalPath)
        {
            if (logicalPath.empty())
                return {};

            const auto path = std::filesystem::path(logicalPath).lexically_normal();
            if (path.is_absolute() || *path.begin() == "resources" || *path.begin() == "..")
                return path.generic_string();

            return (std::filesystem::path("resources/assets") / path).generic_string();
        }
    } // namespace

    VisualAsset::VisualAsset(const EcsControllerContext& context,
                             const tools::AssetManifest& manifest,
                             const glm::vec4&            tint)
        : bounds{manifest.bounds.min, manifest.bounds.max}
    {
        const auto path = resourceAssetPath(manifest.modelPath);
        if (path.empty())
            throw std::runtime_error("Missing visual asset path for " + manifest.displayName);

        if (manifest.materialMode == tools::AssetMaterialMode::UnlitTextureOverride)
        {
            overrideMaterial.emplace();
            overrideMaterial->texturePath = resourceAssetPath(manifest.fallbackTexturePath);
            overrideMaterial->baseColor   = tint;
            overrideMaterial->doubleSided = true;
        }

        if (assets::isCookedMeshAssetPath(path))
        {
            mesh = {path, !overrideMaterial};
            return;
        }

        const auto result = requestGtsModel(context, path);
        if (!result.succeeded())
        {
            std::string message = "Failed to load model " + path;
            for (const auto& diagnostic : result.diagnostics())
                message += "\n" + diagnostic.message;
            throw std::runtime_error(message);
        }
        model = result.handle();
    }

    MaterialReferenceComponent VisualAsset::materialReference(ECSWorld& world) const
    {
        if (!overrideMaterial)
            return {materialRuntime(world).defaultStandardSurfaceMaterial()};
        return sharedSurfaceMaterialReference(world, *overrideMaterial);
    }

    void VisualAsset::preload(const EcsControllerContext& context) const
    {
        if (!model)
            preloadStaticMesh(context, mesh);
        if (!model || overrideMaterial)
            materialReference(context.world);
    }

    Entity VisualAsset::instantiate(ECSWorld& world, const TransformComponent& transform) const
    {
        if (!model)
            return world.createEntityWith(transform, mesh, materialReference(world), bounds);

        auto created = modelInstances(world).create(model);
        if (!created.succeeded())
        {
            std::string message = "Failed to instantiate model";
            for (const auto& diagnostic : created.diagnostics)
                message += "\n" + diagnostic.message;
            throw std::runtime_error(message);
        }
        applyModelMaterial(world, *created.instance);
        return world.createEntityWith(transform, ModelInstanceComponent{std::move(created.instance)}, bounds);
    }

    void VisualAsset::applyMaterial(ECSWorld& world, Entity entity) const
    {
        if (model)
        {
            if (!world.hasComponent<ModelInstanceComponent>(entity))
                throw std::invalid_argument("Expected a model instance");
            auto& target = world.getComponent<ModelInstanceComponent>(entity);
            if (!target.instance)
                throw std::invalid_argument("Missing model instance");
            applyModelMaterial(world, *target.instance);
            return;
        }
        if (!world.hasComponent<StaticMeshComponent>(entity))
            throw std::invalid_argument("Expected a static mesh");
        auto       target    = world.getComponent<StaticMeshComponent>(entity);
        const auto reference = materialReference(world);
        if (target.useMeshMaterials != mesh.useMeshMaterials)
        {
            target.useMeshMaterials = mesh.useMeshMaterials;
            world.addComponent(entity, target);
        }
        world.addComponent(entity, reference);
    }

    void VisualAsset::applyModelMaterial(ECSWorld& world, GtsModelInstance& instance) const
    {
        if (overrideMaterial)
        {
            const auto status =
                instance.setMaterialOverride(materialReference(world).material, materialRuntime(world).lifetimeToken());
            if (!status.succeeded())
                throw std::runtime_error("Model material override: " + status.diagnostics.front().message);
        }
        else
            instance.clearMaterialOverride();
    }
} // namespace gts::rendering
