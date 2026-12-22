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
        if (overrideMaterial)
        {
            const auto status = created.instance->setMaterialOverride(materialReference(world).material,
                                                                      materialRuntime(world).lifetimeToken());
            if (!status.succeeded())
                throw std::runtime_error("Model material override: " + status.diagnostics.front().message);
        }
        return world.createEntityWith(transform, ModelInstanceComponent{std::move(created.instance)}, bounds);
    }
} // namespace gts::rendering
