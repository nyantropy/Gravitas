#include "VisualAsset.h"

#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "GtsModels.h"
#include "MaterialRuntime.h"
#include "MeshAssetGeometry.h"
#include "RuntimeAssetPolicy.h"
#include "TransformComponent.h"

namespace gts::rendering
{
    namespace
    {
        GtsModelHandle requireModel(const EcsControllerContext& context, const GtsModelRequest& request)
        {
            const auto  result = requestGtsModel(context, request);
            std::string diagnostics;
            for (const auto& diagnostic : result.diagnostics())
                diagnostics += diagnostic.location + ": " + diagnostic.message + "\n";
            if (!result.succeeded())
                throw std::runtime_error("Required model " + request.path.string() + ": " + diagnostics);
            if (!diagnostics.empty())
                std::clog << request.path << ": " << diagnostics;
            return result.handle();
        }
    } // namespace

    GtsModelHandle
    loadAssetModel(const EcsControllerContext& context, const std::string& manifestPath, GtsModelCapabilities required)
    {
        return loadAssetModel(context, assets::loadAssetManifestOrThrow(manifestPath), required);
    }

    GtsModelHandle loadAssetModel(const EcsControllerContext&  context,
                                  const assets::AssetManifest& manifest,
                                  GtsModelCapabilities         required)
    {
        if (manifest.materialMode != assets::AssetMaterialMode::CookedMeshMaterials)
            throw std::invalid_argument("Model handles require authored materials: " + manifest.id);
        return requireModel(context, {manifest.runtimeModelPath(), required});
    }

    std::vector<assets::AppearancePart> visualParts(const ECSWorld& world, Entity entity)
    {
        if (world.hasComponent<StaticMeshComponent>(entity))
        {
            const auto& mesh = world.getComponent<StaticMeshComponent>(entity);
            if (!mesh.useMeshMaterials)
                return {};
            return loadMeshAppearanceParts(mesh.meshPath);
        }
        const auto& instance = world.getComponent<ModelInstanceComponent>(entity).instance;
        if (!instance)
            throw std::invalid_argument("Missing model instance");
        const auto parts = instance->appearanceParts();
        return {parts.begin(), parts.end()};
    }

    std::vector<assets::PartStyle> setVisualAppearance(ECSWorld&                                  world,
                                                       Entity                                     entity,
                                                       std::span<const assets::AppearancePart>    parts,
                                                       const assets::AssetAppearances&            appearances,
                                                       const std::string&                         variant,
                                                       std::optional<assets::MaterialColorSource> preview)
    {
        if (world.hasComponent<ModelInstanceComponent>(entity))
        {
            const auto& instance = world.getComponent<ModelInstanceComponent>(entity).instance;
            if (!instance)
                throw std::invalid_argument("Missing model instance");
            const auto styles = instance->setAppearance(appearances, variant, preview);
            return {styles.begin(), styles.end()};
        }
        auto mesh = world.getComponent<StaticMeshComponent>(entity);
        if (!mesh.useMeshMaterials || parts.empty())
            throw std::invalid_argument("Appearance selection requires authored mesh materials");
        auto styles = assets::resolveAppearance(parts, appearances, variant, preview);
        if (mesh.partStyles != styles)
        {
            mesh.partStyles = styles;
            world.addComponent(entity, mesh);
        }
        return styles;
    }

    VisualAsset::VisualAsset(const EcsControllerContext&  context,
                             const assets::AssetManifest& manifest,
                             const glm::vec4&             tint,
                             const bool                   unlit,
                             const std::string&           variant)
        : appearances(manifest.appearances), variantName(variant), bounds{manifest.bounds.min, manifest.bounds.max}
    {
        const auto path = manifest.runtimeModelPath();
        const bool flat = assets::isCookedMeshAssetPath(path);

        if (manifest.materialMode == assets::AssetMaterialMode::UnlitTextureOverride || (unlit && !flat))
        {
            overrideMaterial.emplace();
            overrideMaterial->shaderFamily = MaterialShaderFamily::Unlit;
            if (!manifest.baseColorTexturePath.empty())
                overrideMaterial->texturePath = "resources/assets/" + manifest.baseColorTexturePath;
        }

        if (flat)
        {
            if (!variant.empty() || appearances != assets::AssetAppearances{})
                mesh.partStyles = assets::resolveAppearance(loadMeshAppearanceParts(path), appearances, variant);
            mesh.meshPath         = path;
            mesh.useMeshMaterials = !overrideMaterial;
            mesh.tint             = tint;
            mesh.unlit            = unlit || manifest.materialMode == assets::AssetMaterialMode::UnlitMeshMaterials;
            return;
        }

        if (manifest.materialMode == assets::AssetMaterialMode::UnlitMeshMaterials)
            throw std::invalid_argument("Unlit mesh materials require a flat mesh: " + path);
        modelTint = tint;
        model     = requireModel(context, {path, {.geometry = true}});
    }

    MaterialReferenceComponent VisualAsset::materialReference(ECSWorld& world) const
    {
        if (!overrideMaterial)
            return {materialRuntime(world).defaultMaterial()};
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
        return world.createEntityWith(
            transform, ModelInstanceComponent{std::move(created.instance), modelTint}, bounds);
    }

    MaterialInstanceHandle VisualAsset::sharedMeshMaterial(const EcsControllerContext& context,
                                                           std::string_view            sourceName) const
    {
        if (model || overrideMaterial || sourceName.empty())
            throw std::invalid_argument("Named mesh materials require a static mesh with its own materials");

        const auto&            materials = materialRuntime(context.world);
        MaterialInstanceHandle match;
        for (const auto handle : preloadStaticMesh(context, mesh))
        {
            const auto* instance = materials.getInstance(handle);
            if (!instance || instance->sourceName != sourceName)
                continue;
            if (match.valid() && match != handle)
                throw std::runtime_error("Ambiguous material '" + std::string(sourceName) + "' in " + mesh.meshPath);
            match = handle;
        }
        if (!match.valid())
            throw std::runtime_error("Missing material '" + std::string(sourceName) + "' in " + mesh.meshPath);
        return match;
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
            target.tint = modelTint;
            return;
        }
        if (!world.hasComponent<StaticMeshComponent>(entity))
            throw std::invalid_argument("Expected a static mesh");
        auto       target    = world.getComponent<StaticMeshComponent>(entity);
        const auto reference = materialReference(world);
        if (target.useMeshMaterials != mesh.useMeshMaterials || target.tint != mesh.tint || target.unlit != mesh.unlit ||
            target.partStyles != mesh.partStyles)
        {
            target.useMeshMaterials = mesh.useMeshMaterials;
            target.partStyles       = mesh.partStyles;
            target.tint             = mesh.tint;
            target.unlit            = mesh.unlit;
            world.addComponent(entity, target);
        }
        world.addComponent(entity, reference);
    }

    void VisualAsset::applyModelMaterial(ECSWorld& world, GtsModelInstance& instance) const
    {
        instance.setAppearance(appearances, variantName);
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
