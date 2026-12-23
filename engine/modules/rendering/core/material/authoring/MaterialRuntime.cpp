#include "MaterialRuntime.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include "IResourceProvider.h"
#include "MaterialGpuState.h"

namespace gts::rendering
{
    struct MaterialRuntime::GpuCache
    {
        std::unordered_map<MaterialInstanceHandle, MaterialGpuState> states;
        std::uint32_t                                                nextHandle = 1;
    };

    MaterialRuntime::MaterialRuntime()
        : lifetime(std::make_shared<const int>(0)), gpuCache(std::make_unique<GpuCache>())
    {
        MaterialDefinition definition;
        definition.shaderFamily = MaterialShaderFamily::Unlit;
        defaultDefinitionHandle = createDefinition(definition);
        if (!definitions.empty())
            definitions.back().builtIn = true;

        MaterialInstance defaultInstance;
        defaultInstance.definition             = defaultDefinitionHandle;
        defaultInstance.baseColorTexture       = MaterialTextureBinding::assetPath({});
        defaultInstance.renderState.alphaMode  = MaterialAlphaMode::Opaque;
        defaultInstance.renderState.depthWrite = true;
        defaultMaterialHandle                  = createInstanceInternal(defaultInstance, true);

        MaterialInstance vertexColorInstance        = defaultInstance;
        vertexColorInstance.vertexColorOnly         = true;
        vertexColorInstance.renderState.doubleSided = true;
        vertexColorOnlyMaterialHandle               = createInstanceInternal(vertexColorInstance, true);

        MaterialDefinition standardDefinition;
        standardDefinition.shaderFamily = MaterialShaderFamily::StandardSurface;
        standardSurfaceDefinitionHandle = createDefinition(standardDefinition);
        if (!definitions.empty())
            definitions.back().builtIn = true;

        MaterialInstance standardInstance;
        standardInstance.definition             = standardSurfaceDefinitionHandle;
        standardInstance.baseColorTexture       = MaterialTextureBinding::assetPath({});
        standardInstance.baseColor              = {1.0f, 1.0f, 1.0f, 1.0f};
        standardInstance.metallic               = 0.0f;
        standardInstance.roughness              = 1.0f;
        standardInstance.renderState.alphaMode  = MaterialAlphaMode::Opaque;
        standardInstance.renderState.depthWrite = true;
        defaultStandardSurfaceMaterialHandle    = createInstanceInternal(standardInstance, true);

        waterDefinitionHandle      = createDefinition({MaterialShaderFamily::Water});
        definitions.back().builtIn = true;
    }

    MaterialDefinitionHandle MaterialRuntime::surfaceDefinition(const MaterialShaderFamily family) const
    {
        switch (family)
        {
        case MaterialShaderFamily::Water:
            return waterDefinitionHandle;
        case MaterialShaderFamily::StandardSurface:
            return standardSurfaceDefinitionHandle;
        case MaterialShaderFamily::Unlit:
            return defaultDefinitionHandle;
        }
        throw std::invalid_argument("Unknown surface shader family");
    }

    MaterialRuntime::~MaterialRuntime() = default;

    std::weak_ptr<const int> MaterialRuntime::lifetimeToken() const
    {
        return lifetime;
    }

    MaterialFrameState MaterialRuntime::frameState(MaterialInstanceHandle handle) const
    {
        if (!isInstanceAlive(handle))
            return {};
        const auto* gpu   = getGpuState(handle);
        auto        state = describeInstance(handle, gpu ? gpu->textures : MaterialTextureIds{});
        if (gpu)
            state.gpuHandle = gpu->gpuHandle;
        return makeMaterialFrameState(state);
    }

    MaterialDefinitionHandle MaterialRuntime::createDefinition(const MaterialDefinition& definition)
    {
        DefinitionSlot slot;
        slot.definition = definition;
        slot.alive      = true;
        slot.generation = 1;

        definitions.push_back(slot);
        return {static_cast<uint32_t>(definitions.size()), slot.generation};
    }

    bool MaterialRuntime::destroyDefinition(MaterialDefinitionHandle handle)
    {
        const DefinitionSlot* slot = findDefinitionSlot(handle);
        if (slot == nullptr || slot->builtIn)
            return false;

        for (const InstanceSlot& instance : instances)
        {
            if (instance.alive && instance.instance.definition == handle)
                return false;
        }

        definitions[handle.id - 1].alive = false;
        definitions[handle.id - 1].generation += 1;
        return true;
    }

    MaterialInstanceHandle MaterialRuntime::createInstance(const MaterialInstance& instance)
    {
        return createInstanceInternal(instance, false);
    }

    MaterialInstanceHandle MaterialRuntime::cloneInstance(MaterialInstanceHandle source)
    {
        const MaterialInstance* instance = getInstance(source);
        if (instance == nullptr)
            instance = getInstance(defaultMaterial());

        MaterialInstance clone = *instance;
        clone.version          = 1;
        return createInstance(clone);
    }

    bool MaterialRuntime::destroyInstance(MaterialInstanceHandle handle)
    {
        InstanceSlot* slot = findInstanceSlot(handle);
        if (slot == nullptr || slot->builtIn)
            return false;

        slot->alive = false;
        slot->generation += 1;
        if (gpuCache->states.erase(handle))
            ++gpuRevision;
        queueMaterialSync(handle);
        return true;
    }

    const MaterialDefinition* MaterialRuntime::getDefinition(MaterialDefinitionHandle handle) const
    {
        const DefinitionSlot* slot = findDefinitionSlot(handle);
        return slot == nullptr ? nullptr : &slot->definition;
    }

    const MaterialInstance* MaterialRuntime::getInstance(MaterialInstanceHandle handle) const
    {
        const InstanceSlot* slot = findInstanceSlot(handle);
        return slot == nullptr ? nullptr : &slot->instance;
    }

    bool MaterialRuntime::isInstanceAlive(MaterialInstanceHandle handle) const
    {
        return findInstanceSlot(handle) != nullptr;
    }

    bool MaterialRuntime::setInstance(MaterialInstanceHandle handle, const MaterialInstance& next)
    {
        InstanceSlot* slot = findInstanceSlot(handle);
        if (slot == nullptr)
            return false;

        MaterialInstance copy = next;
        if (getDefinition(copy.definition) == nullptr)
            copy.definition = defaultDefinitionHandle;
        sanitizeMaterialInstance(copy);
        copy.version   = slot->instance.version + 1;
        slot->instance = copy;
        queueMaterialSync(handle);
        return true;
    }

    bool MaterialRuntime::modifyInstance(MaterialInstanceHandle                        handle,
                                         const std::function<bool(MaterialInstance&)>& modify)
    {
        InstanceSlot* slot = findInstanceSlot(handle);
        if (slot == nullptr)
            return false;

        const bool changed = modify(slot->instance);
        if (!changed)
            return false;

        if (getDefinition(slot->instance.definition) == nullptr)
            slot->instance.definition = defaultDefinitionHandle;
        sanitizeMaterialInstance(slot->instance);
        slot->instance.version += 1;
        if (slot->instance.version == 0)
            slot->instance.version = 1;
        queueMaterialSync(handle);
        return true;
    }

    MaterialInstanceHandle MaterialRuntime::defaultMaterial() const
    {
        return defaultMaterialHandle;
    }

    MaterialInstanceHandle MaterialRuntime::vertexColorOnlyMaterial() const
    {
        return vertexColorOnlyMaterialHandle;
    }

    MaterialInstanceHandle MaterialRuntime::defaultStandardSurfaceMaterial() const
    {
        return defaultStandardSurfaceMaterialHandle;
    }

    MaterialInstanceHandle MaterialRuntime::resolveInstanceHandle(MaterialInstanceHandle handle) const
    {
        return isInstanceAlive(handle) ? handle : defaultMaterialHandle;
    }

    MaterialSyncResult MaterialRuntime::synchronizeGpuState(MaterialInstanceHandle requestedHandle,
                                                            IResourceProvider*     resources)
    {
        const MaterialInstanceHandle handle   = resolveInstanceHandle(requestedHandle);
        const MaterialInstance*      instance = getInstance(handle);
        if (instance == nullptr)
            return {};

        auto [it, inserted]     = gpuCache->states.emplace(handle, MaterialGpuState{});
        MaterialGpuState& state = it->second;
        if (inserted)
        {
            state.gpuHandle = {gpuCache->nextHandle++, handle.generation};
            state.instance  = handle;
            ++gpuRevision;
        }

        const MaterialTextureCacheState desiredCache =
            resources == nullptr ? MaterialTextureCacheState{} : makeTextureCacheState(*instance);
        const MaterialTextureIds textureIDs = {
            resolveTexture(MaterialTextureRole::BaseColor, *instance, state, desiredCache, resources),
            resolveTexture(MaterialTextureRole::MetallicRoughness, *instance, state, desiredCache, resources),
            resolveTexture(MaterialTextureRole::Normal, *instance, state, desiredCache, resources),
            resolveTexture(MaterialTextureRole::AmbientOcclusion, *instance, state, desiredCache, resources),
            resolveTexture(MaterialTextureRole::Emissive, *instance, state, desiredCache, resources),
            resolveTexture(MaterialTextureRole::ToonRamp, *instance, state, desiredCache, resources)};
        if (textureIDs.baseColor == 0 && resources == nullptr)
            return {&state, false, false, false};

        MaterialGpuState next = describeInstance(handle, textureIDs);
        next.gpuHandle        = state.gpuHandle;

        const bool textureChanged = inserted || state.textures != next.textures ||
                                    state.textureCache != next.textureCache || state.featureFlags != next.featureFlags;
        const bool parameterDataChanged = inserted || state.parameters != next.parameters || state.water != next.water;
        const bool topologyChanged =
            state.shaderFamily != next.shaderFamily || state.renderState.alphaMode != next.renderState.alphaMode ||
            state.renderState.blendMode != next.renderState.blendMode ||
            state.renderState.doubleSided != next.renderState.doubleSided ||
            state.renderState.depthWrite != next.renderState.depthWrite ||
            state.vertexColorOnly != next.vertexColorOnly || state.variantKey != next.variantKey;
        const bool parameterChanged = textureChanged || parameterDataChanged;
        const bool versionChanged   = state.uploadedVersion != next.uploadedVersion;
        const bool changed          = inserted || versionChanged || topologyChanged || parameterChanged;

        if (changed)
        {
            state = next;
            if (!inserted)
                ++gpuRevision;
        }

        return {&state, changed, parameterChanged, topologyChanged};
    }

    const MaterialGpuState* MaterialRuntime::getGpuState(MaterialInstanceHandle handle) const
    {
        const auto it = gpuCache->states.find(resolveInstanceHandle(handle));
        return it == gpuCache->states.end() ? nullptr : &it->second;
    }

    void MaterialRuntime::queueMaterialSync(MaterialInstanceHandle handle)
    {
        if (!handle.valid())
            return;

        if (queuedMaterialSet.insert(handle).second)
            queuedMaterials.push_back(handle);
    }

    std::vector<MaterialInstanceHandle> MaterialRuntime::takeQueuedMaterialSyncs()
    {
        std::vector<MaterialInstanceHandle> pending;
        pending.swap(queuedMaterials);
        queuedMaterialSet.clear();
        return pending;
    }

    bool MaterialRuntime::materialNeedsGpuSync(MaterialInstanceHandle requestedHandle) const
    {
        const MaterialInstanceHandle handle   = resolveInstanceHandle(requestedHandle);
        const MaterialInstance*      instance = getInstance(handle);
        if (instance == nullptr)
            return false;

        auto it = gpuCache->states.find(handle);
        return it == gpuCache->states.end() || it->second.uploadedVersion != instance->version;
    }

    MaterialGpuState MaterialRuntime::describeInstance(MaterialInstanceHandle    handle,
                                                       const MaterialTextureIds& textureIDs) const
    {
        const auto*                instance   = getInstance(handle);
        const MaterialDefinition*  definition = getDefinition(instance->definition);
        const MaterialShaderFamily shaderFamily =
            definition != nullptr ? definition->shaderFamily : MaterialShaderFamily::Unlit;

        if (shaderFamily == MaterialShaderFamily::Water &&
            (!materialTextureBindingPresent(instance->normalTexture) || instance->vertexColorOnly ||
             !instance->renderState.depthWrite || instance->renderState.blendMode != MaterialBlendMode::Alpha))
            throw std::invalid_argument("Water requires a flow texture, depth writes and alpha blending");

        MaterialFeatureFlags flags = MaterialFeatureFlags::None;
        if (materialTextureBindingPresent(instance->baseColorTexture))
            flags |= MaterialFeatureFlags::HasBaseColorTexture;
        if (materialTextureBindingPresent(instance->metallicRoughnessTexture))
            flags |= MaterialFeatureFlags::HasMetallicRoughnessTexture;
        if (materialTextureBindingPresent(instance->normalTexture))
            flags |= MaterialFeatureFlags::HasNormalTexture;
        if (materialTextureBindingPresent(instance->ambientOcclusionTexture))
            flags |= MaterialFeatureFlags::HasAmbientOcclusionTexture;
        if (materialTextureBindingPresent(instance->emissiveTexture))
            flags |= MaterialFeatureFlags::HasEmissiveTexture;
        if (shaderFamily == MaterialShaderFamily::StandardSurface && materialTextureBindingPresent(instance->toon.ramp))
            flags |= MaterialFeatureFlags::ToonShading;

        MaterialGpuState next;
        next.instance                     = handle;
        next.uploadedVersion              = instance->version;
        next.shaderFamily                 = shaderFamily;
        next.water                        = instance->water;
        next.textures                     = textureIDs;
        next.baseColorTextureID           = textureIDs.baseColor;
        next.parameters.baseColor         = instance->baseColor;
        next.parameters.surfaceParameters = {
            sanitizeMaterialMetallic(instance->metallic),
            sanitizeMaterialRoughness(instance->roughness),
            sanitizeMaterialNormalScale(instance->normalScale),
            sanitizeMaterialAmbientOcclusionStrength(instance->ambientOcclusionStrength)};
        next.parameters.emissiveFactorStrength =
            glm::vec4(sanitizeMaterialEmissiveFactor(instance->emissiveFactor),
                      sanitizeMaterialEmissiveStrength(instance->emissiveStrength));
        const auto& toon               = instance->toon;
        next.parameters.toonRim        = glm::vec4(toon.rimColor, toon.rimPower);
        next.parameters.toonHighlights = {
            toon.bandOffset, toon.highlightThreshold, toon.highlightSoftness, toon.highlightStrength};
        next.renderState     = instance->renderState;
        next.vertexColorOnly = instance->vertexColorOnly;
        next.featureFlags    = flags;

        const uint64_t shader    = static_cast<uint64_t>(shaderFamily) & 0xFFull;
        const uint64_t alphaMode = static_cast<uint64_t>(instance->renderState.alphaMode) & 0x3ull;
        // Blend mode is part of the backend material variant key while alpha and
        // additive rendering use separate pipeline states.
        const uint64_t blendMode   = static_cast<uint64_t>(instance->renderState.blendMode) & 0x3ull;
        const uint64_t depth       = instance->renderState.depthWrite ? 1ull : 0ull;
        const uint64_t sidedness   = instance->renderState.doubleSided ? 1ull : 0ull;
        const uint64_t vertexColor = instance->vertexColorOnly ? 1ull : 0ull;
        const uint64_t normalMap   = hasMaterialFeature(flags, MaterialFeatureFlags::HasNormalTexture) ? 1ull : 0ull;
        next.variantKey = MaterialVariantKey{(normalMap << 16) | (shader << 8) | (alphaMode << 5) | (blendMode << 3) |
                                             (depth << 2) | (sidedness << 1) | vertexColor};

        next.textureCache = makeTextureCacheState(*instance);

        return next;
    }

    MaterialInstanceHandle MaterialRuntime::createInstanceInternal(MaterialInstance instance, bool builtIn)
    {
        if (getDefinition(instance.definition) == nullptr)
            instance.definition = defaultDefinitionHandle;
        sanitizeMaterialInstance(instance);
        if (instance.version == 0)
            instance.version = 1;

        InstanceSlot slot;
        slot.instance   = std::move(instance);
        slot.alive      = true;
        slot.builtIn    = builtIn;
        slot.generation = 1;

        instances.push_back(slot);
        const MaterialInstanceHandle handle{static_cast<uint32_t>(instances.size()), slot.generation};
        if (!builtIn)
            queueMaterialSync(handle);
        return handle;
    }

    void MaterialRuntime::sanitizeMaterialInstance(MaterialInstance& instance)
    {
        instance.metallic                 = sanitizeMaterialMetallic(instance.metallic);
        instance.roughness                = sanitizeMaterialRoughness(instance.roughness);
        instance.normalScale              = sanitizeMaterialNormalScale(instance.normalScale);
        instance.ambientOcclusionStrength = sanitizeMaterialAmbientOcclusionStrength(instance.ambientOcclusionStrength);
        instance.emissiveFactor           = sanitizeMaterialEmissiveFactor(instance.emissiveFactor);
        instance.emissiveStrength         = sanitizeMaterialEmissiveStrength(instance.emissiveStrength);

        const auto clampFinite = [](const float value, const float minimum, const float maximum, const float fallback)
        {
            return std::isfinite(value) ? std::clamp(value, minimum, maximum) : fallback;
        };
        auto& water             = instance.water;
        water.flowVelocity.x    = clampFinite(water.flowVelocity.x, -1000.0f, 1000.0f, 0.0f);
        water.flowVelocity.y    = clampFinite(water.flowVelocity.y, -1000.0f, 1000.0f, 0.0f);
        water.displacement      = clampFinite(water.displacement, 0.0f, 100.0f, 0.0f);
        water.turbulence        = clampFinite(water.turbulence, 0.0f, 1.0f, 0.2f);
        water.deepColor         = sanitizeMaterialEmissiveFactor(water.deepColor);
        water.absorption        = clampFinite(water.absorption, 0.0f, 1000.0f, 1.0f);
        water.refraction        = clampFinite(water.refraction, 0.0f, 0.1f, 0.012f);
        water.foam              = clampFinite(water.foam, 0.0f, 1.0f, 0.0f);
        auto& toon              = instance.toon;
        toon.rimColor           = sanitizeMaterialEmissiveFactor(toon.rimColor);
        toon.rimPower           = clampFinite(toon.rimPower, 0.1f, 64.0f, 4.0f);
        toon.bandOffset         = clampFinite(toon.bandOffset, -1.0f, 1.0f, 0.0f);
        toon.highlightThreshold = clampFinite(toon.highlightThreshold, 0.0f, 1.0f, 0.97f);
        toon.highlightSoftness  = clampFinite(toon.highlightSoftness, 0.001f, 1.0f, 0.015f);
        toon.highlightStrength  = sanitizeMaterialEmissiveStrength(toon.highlightStrength);
        toon.ramp.colorSpace    = textureColorSpaceForRole(MaterialTextureRole::ToonRamp);

        instance.baseColorTexture.colorSpace         = textureColorSpaceForRole(MaterialTextureRole::BaseColor);
        instance.metallicRoughnessTexture.colorSpace = textureColorSpaceForRole(MaterialTextureRole::MetallicRoughness);
        instance.normalTexture.colorSpace            = textureColorSpaceForRole(MaterialTextureRole::Normal);
        instance.ambientOcclusionTexture.colorSpace  = textureColorSpaceForRole(MaterialTextureRole::AmbientOcclusion);
        instance.emissiveTexture.colorSpace          = textureColorSpaceForRole(MaterialTextureRole::Emissive);
    }

    const MaterialRuntime::DefinitionSlot* MaterialRuntime::findDefinitionSlot(MaterialDefinitionHandle handle) const
    {
        if (!handle.valid() || handle.id > definitions.size())
            return nullptr;

        const DefinitionSlot& slot = definitions[handle.id - 1];
        if (!slot.alive || slot.generation != handle.generation)
            return nullptr;
        return &slot;
    }

    MaterialRuntime::InstanceSlot* MaterialRuntime::findInstanceSlot(MaterialInstanceHandle handle)
    {
        if (!handle.valid() || handle.id > instances.size())
            return nullptr;

        InstanceSlot& slot = instances[handle.id - 1];
        if (!slot.alive || slot.generation != handle.generation)
            return nullptr;
        return &slot;
    }

    const MaterialRuntime::InstanceSlot* MaterialRuntime::findInstanceSlot(MaterialInstanceHandle handle) const
    {
        if (!handle.valid() || handle.id > instances.size())
            return nullptr;

        const InstanceSlot& slot = instances[handle.id - 1];
        if (!slot.alive || slot.generation != handle.generation)
            return nullptr;
        return &slot;
    }

    const MaterialTextureBinding& MaterialRuntime::textureBindingForRole(const MaterialInstance& instance,
                                                                         MaterialTextureRole     role)
    {
        switch (role)
        {
        case MaterialTextureRole::BaseColor:
            return instance.baseColorTexture;
        case MaterialTextureRole::MetallicRoughness:
            return instance.metallicRoughnessTexture;
        case MaterialTextureRole::Normal:
            return instance.normalTexture;
        case MaterialTextureRole::AmbientOcclusion:
            return instance.ambientOcclusionTexture;
        case MaterialTextureRole::Emissive:
            return instance.emissiveTexture;
        case MaterialTextureRole::ToonRamp:
            return instance.toon.ramp;
        }
        return instance.baseColorTexture;
    }

    texture_id_type MaterialRuntime::textureIdForRole(const MaterialTextureIds& textures, MaterialTextureRole role)
    {
        switch (role)
        {
        case MaterialTextureRole::BaseColor:
            return textures.baseColor;
        case MaterialTextureRole::MetallicRoughness:
            return textures.metallicRoughness;
        case MaterialTextureRole::Normal:
            return textures.normal;
        case MaterialTextureRole::AmbientOcclusion:
            return textures.ambientOcclusion;
        case MaterialTextureRole::Emissive:
            return textures.emissive;
        case MaterialTextureRole::ToonRamp:
            return textures.toonRamp;
        }
        return textures.baseColor;
    }

    std::string MaterialRuntime::assetPathForRole(const MaterialInstance& instance, MaterialTextureRole role)
    {
        const MaterialTextureBinding& texture = textureBindingForRole(instance, role);
        return texture.source == MaterialTextureSource::AssetPath ? texture.path : std::string{};
    }

    MaterialTextureCacheState MaterialRuntime::makeTextureCacheState(const MaterialInstance& instance)
    {
        MaterialTextureCacheState cache;
        cache.baseColorPath               = assetPathForRole(instance, MaterialTextureRole::BaseColor);
        cache.metallicRoughnessPath       = assetPathForRole(instance, MaterialTextureRole::MetallicRoughness);
        cache.normalPath                  = assetPathForRole(instance, MaterialTextureRole::Normal);
        cache.ambientOcclusionPath        = assetPathForRole(instance, MaterialTextureRole::AmbientOcclusion);
        cache.emissivePath                = assetPathForRole(instance, MaterialTextureRole::Emissive);
        cache.toonRampPath                = assetPathForRole(instance, MaterialTextureRole::ToonRamp);
        cache.baseColorColorSpace         = textureColorSpaceForRole(MaterialTextureRole::BaseColor);
        cache.metallicRoughnessColorSpace = textureColorSpaceForRole(MaterialTextureRole::MetallicRoughness);
        cache.normalColorSpace            = textureColorSpaceForRole(MaterialTextureRole::Normal);
        cache.ambientOcclusionColorSpace  = textureColorSpaceForRole(MaterialTextureRole::AmbientOcclusion);
        cache.emissiveColorSpace          = textureColorSpaceForRole(MaterialTextureRole::Emissive);
        return cache;
    }

    texture_id_type MaterialRuntime::resolveTexture(MaterialTextureRole              role,
                                                    const MaterialInstance&          instance,
                                                    const MaterialGpuState&          currentState,
                                                    const MaterialTextureCacheState& desiredCache,
                                                    IResourceProvider*               resources) const
    {
        const MaterialTextureBinding& texture = textureBindingForRole(instance, role);
        if (texture.source == MaterialTextureSource::ResolvedTexture)
        {
            if (texture.resolvedTextureID != 0)
                return texture.resolvedTextureID;
        }

        if (resources == nullptr)
            return textureIdForRole(currentState.textures, role);

        const texture_id_type currentTexture = textureIdForRole(currentState.textures, role);
        if (currentTexture != 0)
        {
            bool matches = false;
            switch (role)
            {
            case MaterialTextureRole::BaseColor:
                matches = currentState.textureCache.baseColorPath == desiredCache.baseColorPath &&
                          currentState.textureCache.baseColorColorSpace == desiredCache.baseColorColorSpace;
                break;
            case MaterialTextureRole::MetallicRoughness:
                matches =
                    currentState.textureCache.metallicRoughnessPath == desiredCache.metallicRoughnessPath &&
                    currentState.textureCache.metallicRoughnessColorSpace == desiredCache.metallicRoughnessColorSpace;
                break;
            case MaterialTextureRole::Normal:
                matches = currentState.textureCache.normalPath == desiredCache.normalPath &&
                          currentState.textureCache.normalColorSpace == desiredCache.normalColorSpace;
                break;
            case MaterialTextureRole::AmbientOcclusion:
                matches =
                    currentState.textureCache.ambientOcclusionPath == desiredCache.ambientOcclusionPath &&
                    currentState.textureCache.ambientOcclusionColorSpace == desiredCache.ambientOcclusionColorSpace;
                break;
            case MaterialTextureRole::ToonRamp:
                matches = currentState.textureCache.toonRampPath == desiredCache.toonRampPath;
                break;
            case MaterialTextureRole::Emissive:
                matches = currentState.textureCache.emissivePath == desiredCache.emissivePath &&
                          currentState.textureCache.emissiveColorSpace == desiredCache.emissiveColorSpace;
                break;
            }

            if (matches)
                return currentTexture;
        }

        if (texture.source == MaterialTextureSource::ResolvedTexture || texture.source == MaterialTextureSource::None ||
            texture.path.empty())
        {
            return resources->requestMaterialFallbackTexture(role);
        }

        return resources->requestTexture(texture.path, textureColorSpaceForRole(role));
    }

} // namespace gts::rendering
