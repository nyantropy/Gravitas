#include "GtsModelMaterialRealization.h"
#include "GtsRuntimeModelMaterials.h"
#include "ECSWorld.h"
#include "IResourceProvider.h"
#include "AssetSerializers.h"
#include "MaterialRuntimeAccess.h"

#include <stdexcept>
#include "MaterialAssetRealization.h"
#include "GtsModelResource.h"
#include "GtsModelAsset.h"
#include "GtsScalarImagePacking.h"

using gts::rendering::MaterialAssetRealization;
using gts::rendering::MaterialAssetSerializer;
using gts::rendering::MaterialRuntime;

GtsModelMaterialRealization::GtsModelMaterialRealization(MaterialRuntime& runtime, IResourceProvider* resources)
    : runtime(runtime), resources(resources), lifetime(runtime.lifetimeToken())
{
}

std::shared_ptr<const GtsDecodedImage> GtsModelMaterialRealization::loadImage(const GtsModelHandle& model,
                                                                              uint32_t              index)
{
    auto& cache = images[model];
    if (auto found = cache.find(index); found != cache.end())
        return found->second;
    const auto* canonical = model->canonicalModel();
    if (!canonical || index >= canonical->images.size())
        throw std::runtime_error("Invalid image index " + std::to_string(index));
    const auto& source  = canonical->images[index].source;
    auto        decoded = std::make_shared<GtsDecodedImage>();
    std::string error;
    if (const auto* path = std::get_if<std::filesystem::path>(&source))
    {
        if (!path->is_absolute())
            throw std::runtime_error("Canonical image lacks an absolute imported source path: " + path->string());
        const auto normalized = std::filesystem::weakly_canonical(*path);
        if (auto found = externalImages.find(normalized); found != externalImages.end())
            return cache[index] = found->second;
        if (!decodeGtsImage(normalized, *decoded, &error))
            throw std::runtime_error(error);
        externalImages[normalized] = decoded;
    }
    else if (!decodeGtsImage(std::span<const uint8_t>(std::get<GtsModelEmbeddedImage>(source).bytes), *decoded, &error))
        throw std::runtime_error("Image " + std::to_string(index) + ": " + error);
    return cache[index] = std::move(decoded);
}

MaterialTextureBinding GtsModelMaterialRealization::realizeTexture(std::shared_ptr<const GtsDecodedImage>    image,
                                                                   MaterialTextureRole                       role,
                                                                   const gts::rendering::TextureSamplerDesc& sampler)
{
    if (!resources)
        throw std::runtime_error("Texture realization requires a resource provider");
    const auto id = resources->requestMemoryTexture(std::move(image), role, sampler);
    if (!id)
        throw std::runtime_error("Resource provider failed to create a memory texture");
    return MaterialTextureBinding::resolved(id, textureColorSpaceForRole(role));
}

GtsModelMaterialResult GtsModelMaterialRealization::realize(std::shared_ptr<const GtsRealizedModel> model)
{
    const std::string identity = model && model->model ? model->model->identityPath().string() : "model";
    std::string       context  = identity;
    std::vector<MaterialInstanceHandle> allocated;
    const auto                          hasAllTextures = [](const auto& sync)
    {
        return sync.state && sync.state->textures.baseColor && sync.state->textures.normal &&
               sync.state->textures.metallicRoughness && sync.state->textures.ambientOcclusion &&
               sync.state->textures.emissive;
    };
    try
    {
        if (lifetime.expired())
            throw std::runtime_error("Material runtime has expired");
        if (!model || !model->model)
            throw std::runtime_error("Missing realized model");
        if (auto found = models.find(model); found != models.end() && found->second.materials->valid())
            return found->second;
        struct Pending
        {
            MaterialInstanceHandle  handle;
            MaterialInstance        instance;
            MaterialShaderFamily    family = MaterialShaderFamily::StandardSurface;
            std::optional<uint32_t> slot;
        };
        std::map<std::string, Pending>        pending;
        std::vector<std::vector<std::string>> keys;
        for (const auto& geometry : model->geometry)
        {
            auto& ranges = keys.emplace_back();
            for (const auto& primitive : geometry.primitives())
            {
                std::string             key;
                std::optional<uint32_t> slot;
                std::filesystem::path   path;
                if (const auto* canonical = std::get_if<uint32_t>(&primitive.material))
                {
                    slot = *canonical;
                    key  = "slot:" + std::to_string(*slot);
                }
                else if (const auto* external = std::get_if<GtsExternalMaterialReference>(&primitive.material))
                {
                    if (external->reference.logicalPath.empty())
                        throw std::runtime_error("ID-only material reference has no path resolver");
                    path = std::filesystem::weakly_canonical(external->referenceDirectory /
                                                             external->reference.logicalPath);
                    key  = "external:" + std::to_string(external->reference.id) + ":" + path.generic_string();
                }
                ranges.push_back(key);
                if (key.empty() || pending.contains(key))
                    continue;
                context = identity + ": " + key;
                Pending item;
                item.slot   = slot;
                item.handle = slot ? canonicalHandles[model->model][*slot] : externalHandles[key];
                if (!runtime.isInstanceAlive(item.handle))
                {
                    item.handle = {};
                    if (slot)
                    {
                        const auto& modelHandle   = model->model;
                        const auto  canonicalSlot = *slot;

                        const auto* canonical = modelHandle->canonicalModel();
                        if (!canonical || canonicalSlot >= canonical->materials.size())
                            throw std::runtime_error("Invalid canonical material slot");
                        const auto&      source = canonical->materials[canonicalSlot];
                        MaterialInstance instance;
                        instance.baseColor                = source.baseColor;
                        instance.metallic                 = source.metallic;
                        instance.roughness                = source.roughness;
                        instance.normalScale              = source.normalScale;
                        instance.ambientOcclusionStrength = source.ambientOcclusionStrength;
                        instance.emissiveFactor           = source.emissiveFactor;
                        instance.emissiveStrength         = source.emissiveStrength;
                        instance.renderState.alphaMode =
                            source.alphaMode == GtsModelAlphaMode::Blend  ? MaterialAlphaMode::Blend
                            : source.alphaMode == GtsModelAlphaMode::Mask ? MaterialAlphaMode::Mask
                                                                          : MaterialAlphaMode::Opaque;
                        instance.renderState.alphaCutoff = source.alphaCutoff;
                        instance.renderState.doubleSided = source.doubleSided;
                        instance.renderState.depthWrite  = source.alphaMode != GtsModelAlphaMode::Blend;
                        const auto check                 = [](const GtsModelImageBinding& binding)
                        {
                            if (binding.texCoordSet != 0)
                                throw std::runtime_error("Runtime material profile supports only UV0; requested UV" +
                                                         std::to_string(binding.texCoordSet));
                        };
                        const auto direct =
                            [&](const std::optional<GtsModelImageBinding>& binding, MaterialTextureRole role)
                        {
                            if (!binding)
                                return MaterialTextureBinding::assetPath({}, textureColorSpaceForRole(role));
                            check(*binding);
                            return realizeTexture(loadImage(modelHandle, binding->imageIndex), role, binding->sampler);
                        };
                        instance.baseColorTexture = direct(source.baseColorImage, MaterialTextureRole::BaseColor);
                        instance.normalTexture    = direct(source.normalImage, MaterialTextureRole::Normal);
                        instance.emissiveTexture  = direct(source.emissiveImage, MaterialTextureRole::Emissive);
                        const auto scalar = [&](const std::optional<GtsModelScalarImageBinding>& first,
                                                const std::optional<GtsModelScalarImageBinding>& second,
                                                bool                                             metallicRoughness)
                        {
                            if (!first && !second)
                                return MaterialTextureBinding::dataAssetPath({});
                            const auto keyFor = [&](const auto& binding)
                            {
                                if (!binding)
                                    return std::string("none");
                                check(binding->image);
                                return std::to_string(binding->image.imageIndex) + ":" +
                                       std::to_string(static_cast<int>(binding->channel));
                            };
                            const auto key =
                                std::string(metallicRoughness ? "mr:" : "ao:") + keyFor(first) + "/" + keyFor(second);
                            const auto& sampler = (first ? *first : *second).image.sampler;
                            const auto  role    = metallicRoughness ? MaterialTextureRole::MetallicRoughness
                                                                    : MaterialTextureRole::AmbientOcclusion;
                            auto& cache = packedImages[modelHandle];
                            if (auto found = cache.find(key); found != cache.end())
                                return realizeTexture(found->second, role, sampler);
                            const auto a = first ? loadImage(modelHandle, first->image.imageIndex) : nullptr;
                            const auto b = second ? loadImage(modelHandle, second->image.imageIndex) : nullptr;
                            std::array<std::optional<GtsScalarImageChannel>, 4> channels;
                            if (a)
                                channels[metallicRoughness ? 2 : 0] = GtsScalarImageChannel{
                                    a->width, a->height, a->rgba8Pixels, static_cast<uint32_t>(first->channel)};
                            if (b)
                                channels[1] = GtsScalarImageChannel{
                                    b->width, b->height, b->rgba8Pixels, static_cast<uint32_t>(second->channel)};
                            auto        packed = std::make_shared<GtsDecodedImage>();
                            std::string error;
                            if (!packGtsScalarImages(channels, *packed, &error))
                                throw std::runtime_error(error);
                            cache[key] = packed;
                            return realizeTexture(std::move(packed), role, sampler);
                        };
                        instance.metallicRoughnessTexture = scalar(source.metallicImage, source.roughnessImage, true);
                        instance.ambientOcclusionTexture  = scalar(source.ambientOcclusionImage, {}, false);
                        item.instance                     = std::move(instance);
                    }
                    else
                    {
                        gts::rendering::MaterialAssetData data;
                        std::string                       error;
                        if (!MaterialAssetSerializer::readFile(path, data, &error))
                            throw std::runtime_error(error);
                        for (const auto* reference : {&data.baseColorTexture,
                                                      &data.normalTexture,
                                                      &data.emissiveTexture,
                                                      &data.metallicRoughnessTexture,
                                                      &data.ambientOcclusionTexture})
                            if (reference->id != 0 && reference->logicalPath.empty())
                                throw std::runtime_error("ID-only texture reference has no path resolver");
                        item.family   = data.shaderFamily;
                        item.instance = MaterialAssetRealization::makeInstance(data, {}, path.parent_path());
                    }
                    // The existing runtime resolves cooked texture paths during synchronization.
                    // Reject a missing provider before allocating any material instances.
                    if (!resources)
                        for (const auto* binding : {&item.instance.baseColorTexture,
                                                    &item.instance.normalTexture,
                                                    &item.instance.emissiveTexture,
                                                    &item.instance.metallicRoughnessTexture,
                                                    &item.instance.ambientOcclusionTexture})
                            if (binding->source == MaterialTextureSource::AssetPath && !binding->path.empty())
                                throw std::runtime_error("Texture realization requires a resource provider");
                }
                pending.emplace(key, std::move(item));
            }
        }
        // Stage conversion/IO first; publish associations only after the complete set succeeds.
        for (auto& [key, item] : pending)
        {
            if (item.handle.valid())
                continue;
            context     = identity + ": " + key;
            item.handle = MaterialAssetRealization::createInstance(std::move(item.instance), item.family, runtime);
            allocated.push_back(item.handle);
            if (resources)
            {
                const auto sync =
                    gts::rendering::MaterialRuntimeAccess::synchronizeGpuState(runtime, item.handle, resources);
                if (!hasAllTextures(sync))
                    throw std::runtime_error("Material texture/fallback realization failed");
            }
        }
        auto result      = std::make_shared<GtsRuntimeModelMaterials>();
        result->model    = model;
        result->runtime  = &runtime;
        result->lifetime = lifetime;
        for (const auto& ranges : keys)
        {
            auto& bindings = result->bindings.emplace_back();
            for (const auto& key : ranges)
                bindings.push_back(key.empty() ? runtime.defaultMaterial() : pending.at(key).handle);
        }
        if (resources)
        {
            const auto sync = gts::rendering::MaterialRuntimeAccess::synchronizeGpuState(
                runtime, runtime.defaultMaterial(), resources);
            if (!hasAllTextures(sync))
                throw std::runtime_error("Default material texture realization failed");
        }
        for (const auto& [key, item] : pending)
        {
            if (item.slot)
                canonicalHandles[model->model][*item.slot] = item.handle;
            else
                externalHandles[key] = item.handle;
        }
        GtsModelMaterialResult success{result, {}};
        models[model] = success;
        return success;
    }
    catch (const std::exception& error)
    {
        for (const auto handle : allocated)
            runtime.destroyInstance(handle);
        return {nullptr, {{GtsModelDiagnosticSeverity::Error, "model.material.realization", error.what(), context}}};
    }
}

namespace
{
    struct GtsModelMaterialServiceComponent
    {
        std::shared_ptr<GtsModelMaterialRealization> service;
    };
} // namespace
GtsModelMaterialRealization& modelMaterialRealization(ECSWorld& world, IResourceProvider* resources)
{
    if (!world.hasAny<GtsModelMaterialServiceComponent>())
        world.createSingleton<GtsModelMaterialServiceComponent>();
    auto& service = world.getSingleton<GtsModelMaterialServiceComponent>().service;
    auto& runtime = gts::rendering::materialRuntime(world);
    if (!service || service->lifetime.expired() || service->lifetime.lock() != runtime.lifetimeToken().lock() ||
        service->resources != resources)
        service = std::make_shared<GtsModelMaterialRealization>(runtime, resources);
    return *service;
}

bool GtsModelMaterialResult::succeeded() const
{
    return static_cast<bool>(materials);
}
