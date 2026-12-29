#include "SceneRenderStage.h"
#include <bit>
#include "VulkanResult.h"
#include "CameraBufferResource.h"
#include "MeshResource.h"
#include "QueueFamilyIndices.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>
#include <vulkan/vulkan.h>
#include "ThreadPool.h"
#include "GtsFrameGraph.h"
#include "GtsRenderStage.h"
#include "VulkanRenderPass.h"
#include "VulkanRenderPassConfig.h"
#include "VulkanPipeline.h"
#include "VulkanPipelineConfig.h"
#include "FramebufferManager.h"
#include "FramebufferManagerConfig.h"
#include "RenderResourceManager.h"
#include "RenderCommand.h"
#include "RenderViewport.h"
#include "ObjectUBO.h"
#include "GraphicsConstants.h"
#include "BufferUtil.h"
#include "DescriptorSetManager.h"
#include "EditorPreviewRenderData.h"
#include "VulkanBackendContext.h"
#include "VulkanSceneMaterialPushConstants.h"
#include "../skinning/VulkanSkinnedSceneRenderer.h"
#include "VulkanModelStaticDraws.h"

void SceneRenderStage::hashCombine(uint64_t& hash, uint64_t value)
{
    hash ^= value + 0x9e3779b97f4a7c15ull + (hash << 6u) + (hash >> 2u);
}

void SceneRenderStage::hashVec4(uint64_t& hash, const glm::vec4& value)
{
    hashCombine(hash, std::bit_cast<uint32_t>(value.x));
    hashCombine(hash, std::bit_cast<uint32_t>(value.y));
    hashCombine(hash, std::bit_cast<uint32_t>(value.z));
    hashCombine(hash, std::bit_cast<uint32_t>(value.w));
}

void SceneRenderStage::hashMaterialHandle(uint64_t& hash, MaterialInstanceHandle handle)
{
    hashCombine(hash, handle.id);
    hashCombine(hash, handle.generation);
}

void SceneRenderStage::hashMaterialGpuHandle(uint64_t& hash, MaterialGpuHandle handle)
{
    hashCombine(hash, handle.id);
    hashCombine(hash, handle.generation);
}

void SceneRenderStage::prepareBatches(const std::vector<RenderCommand>& renderList,
                                      const MaterialFrameData&          materialFrameData,
                                      uint32_t                          currentFrame)
{
    if (renderList.empty())
    {
        preparedBatches.clear();
        firstWater = waterEnd = 0;
        cachedInstanceSlots.clear();
        batchCacheValid = false;
        return;
    }

    BatchCacheKey nextKey;
    nextKey.commandCount  = static_cast<uint32_t>(renderList.size());
    nextKey.materialCount = static_cast<uint32_t>(materialFrameData.materials.size());
    nextKey.commandHash   = 1469598103934665603ull;
    nextKey.materialHash  = 1099511628211ull;

    hashCombine(nextKey.commandHash, renderList.size());
    for (const RenderCommand& command : renderList)
    {
        hashCombine(nextKey.commandHash, command.meshID);
        hashCombine(nextKey.commandHash, command.firstIndex);
        hashCombine(nextKey.commandHash, command.indexCount);
        hashCombine(nextKey.commandHash, command.objectSSBOSlot);
        hashCombine(nextKey.commandHash, command.cameraViewID);
        hashMaterialHandle(nextKey.commandHash, command.material);
        hashMaterialGpuHandle(nextKey.commandHash, command.materialGpu);
        hashCombine(nextKey.commandHash, command.variantKey.value);
        hashCombine(nextKey.commandHash, static_cast<uint64_t>(command.renderQueue));
        hashCombine(nextKey.commandHash, command.sortKey);
        hashCombine(nextKey.commandHash, static_cast<uint64_t>(command.colorSource));
        hashCombine(nextKey.commandHash, command.submeshMaterials.size());
        for (const SubmeshMaterialRuntimeBinding& binding : command.submeshMaterials)
        {
            hashMaterialHandle(nextKey.commandHash, binding.material);
            hashCombine(nextKey.commandHash, static_cast<uint64_t>(binding.style.source));
            hashCombine(nextKey.commandHash, binding.style.visible);
            hashMaterialGpuHandle(nextKey.commandHash, binding.materialGpu);
            hashCombine(nextKey.commandHash, binding.variantKey.value);
            hashCombine(nextKey.commandHash, static_cast<uint64_t>(binding.renderQueue));
        }
    }

    hashCombine(nextKey.materialHash, materialFrameData.materials.size());
    for (const MaterialFrameState& material : materialFrameData.materials)
    {
        hashMaterialHandle(nextKey.materialHash, material.instance);
        hashMaterialGpuHandle(nextKey.materialHash, material.gpuHandle);
        hashCombine(nextKey.materialHash, material.variantKey.value);
        hashCombine(nextKey.materialHash, static_cast<uint64_t>(material.renderQueue));
        hashCombine(nextKey.materialHash, material.uploadedVersion);
        hashCombine(nextKey.materialHash, static_cast<uint64_t>(material.shaderFamily));
        hashCombine(nextKey.materialHash, material.textures.baseColor);
        hashCombine(nextKey.materialHash, material.textures.metallicRoughness);
        hashCombine(nextKey.materialHash, material.textures.normal);
        hashCombine(nextKey.materialHash, material.textures.ambientOcclusion);
        hashCombine(nextKey.materialHash, material.textures.emissive);
        hashCombine(nextKey.materialHash, material.textures.toonRamp);
        hashCombine(nextKey.materialHash, material.baseColorTextureID);
        hashCombine(nextKey.materialHash, static_cast<uint64_t>(material.featureFlags));
        hashVec4(nextKey.materialHash, material.parameters.baseColor);
        hashVec4(nextKey.materialHash, material.parameters.surfaceParameters);
        hashVec4(nextKey.materialHash, material.parameters.emissiveFactorStrength);
        hashVec4(nextKey.materialHash, material.parameters.toonRim);
        hashVec4(nextKey.materialHash, material.parameters.toonHighlights);
        if (material.shaderFamily == MaterialShaderFamily::Water)
        {
            const auto& water = material.water;
            hashVec4(nextKey.materialHash, {water.flowVelocity, water.displacement, water.turbulence});
            hashVec4(nextKey.materialHash, {water.deepColor, water.absorption});
            hashVec4(nextKey.materialHash, {water.refraction, water.foam, 0, 0});
        }
        hashCombine(nextKey.materialHash, static_cast<uint64_t>(material.renderState.alphaMode));
        hashCombine(nextKey.materialHash, std::bit_cast<uint32_t>(material.renderState.alphaCutoff));
        hashCombine(nextKey.materialHash, material.renderState.doubleSided ? 1u : 0u);
        hashCombine(nextKey.materialHash, material.renderState.depthWrite ? 1u : 0u);
        hashCombine(nextKey.materialHash, static_cast<uint64_t>(material.renderState.blendMode));
        hashCombine(nextKey.materialHash, material.vertexColorOnly ? 1u : 0u);
    }

    if (batchCacheValid && nextKey == cachedBatchKey)
    {
        if (!cachedInstanceSlots.empty())
        {

            auto* instanceData = static_cast<uint32_t*>(instanceBufferMapped[currentFrame]);
            std::memcpy(instanceData, cachedInstanceSlots.data(), cachedInstanceSlots.size() * sizeof(uint32_t));
        }
        lastBatchCacheHit      = true;
        lastPreparedBatchCount = static_cast<uint32_t>(preparedBatches.size());
        lastInstanceSlotCount  = static_cast<uint32_t>(cachedInstanceSlots.size());
        return;
    }

    lastBatchCacheMiss = true;
    preparedBatches.clear();
    cachedInstanceSlots.clear();
    cachedInstanceSlots.reserve(renderList.size());

    auto*    instanceData = static_cast<uint32_t*>(instanceBufferMapped[currentFrame]);
    uint32_t instanceHead = 0;
    for (const RenderCommand& command : renderList)
    {
        const MeshResource* mesh = resources.getMesh(command.meshID);
        if (mesh == nullptr)
            continue;

        auto appendBatch =
            [&](uint32_t firstIndex, uint32_t indexCount, const SubmeshMaterialRuntimeBinding* submeshMaterial)
        {
            if (indexCount == 0 || (submeshMaterial && !submeshMaterial->style.visible))
                return;

            const auto         colorSource = submeshMaterial ? submeshMaterial->style.source : command.colorSource;
            MaterialGpuHandle  materialGpu = command.materialGpu;
            MaterialVariantKey variantKey  = command.variantKey;
            RenderQueue        renderQueue = command.renderQueue;
            if (submeshMaterial != nullptr && submeshMaterial->valid())
            {
                materialGpu = submeshMaterial->materialGpu;
                variantKey  = submeshMaterial->variantKey;
                renderQueue = submeshMaterial->renderQueue;
            }

            const MaterialFrameState* material = materialFrameData.find(materialGpu);
            if (material == nullptr)
                return;

            if (!preparedBatches.empty())
            {
                PreparedBatch& previous = preparedBatches.back();
                if (previous.meshID == command.meshID && previous.materialGpu == materialGpu &&
                    previous.variantKey == variantKey && previous.renderQueue == renderQueue &&
                    previous.colorSource == colorSource && previous.firstIndex == firstIndex &&
                    previous.indexCount == indexCount)
                {
                    instanceData[instanceHead] = command.objectSSBOSlot;
                    cachedInstanceSlots.push_back(command.objectSSBOSlot);
                    instanceHead += 1;
                    previous.instanceCount += 1;
                    return;
                }
            }

            PreparedBatch batch{};
            batch.meshID              = command.meshID;
            batch.materialGpu         = materialGpu;
            batch.variantKey          = variantKey;
            batch.renderQueue         = renderQueue;
            batch.material            = *material;
            batch.colorSource         = colorSource;
            batch.firstIndex          = firstIndex;
            batch.indexCount          = indexCount;
            batch.instanceOffset      = instanceHead;
            batch.instanceCount       = 1;
            batch.mesh                = mesh;
            batch.materialTextureSets = resources.getMaterialTextureDescriptorSets(material->textures);
            batch.litCompatible = batch.material.shaderFamily != MaterialShaderFamily::StandardSurface ||
                                  (batch.mesh != nullptr &&
                                   hasVertexAttribute(batch.mesh->metadata.attributes, VertexAttributeFlags::Normal));
            batch.normalMapCompatible =
                !hasMaterialFeature(batch.material.featureFlags, MaterialFeatureFlags::HasNormalTexture) ||
                batch.material.shaderFamily != MaterialShaderFamily::StandardSurface ||
                (batch.mesh != nullptr &&
                 hasVertexAttribute(batch.mesh->metadata.attributes, VertexAttributeFlags::Normal) &&
                 hasVertexAttribute(batch.mesh->metadata.attributes, VertexAttributeFlags::Tangent) &&
                 hasVertexAttribute(batch.mesh->metadata.attributes, VertexAttributeFlags::UV0));
            batch.effectiveFeatureFlags = material->featureFlags;

            if (!batch.litCompatible && !litFallbackWarningLogged)
            {
                std::cerr << "[rendering] StandardSurface material requires normals; "
                          << "falling back to unlit shading for unsupported mesh " << command.meshID << ".\n";
                litFallbackWarningLogged = true;
            }
            if (!batch.normalMapCompatible)
            {
                batch.effectiveFeatureFlags =
                    withoutMaterialFeature(batch.effectiveFeatureFlags, MaterialFeatureFlags::HasNormalTexture);
                if (!normalMapFallbackWarningLogged)
                {
                    std::cerr << "[rendering] StandardSurface normal map requires normals, tangents, and UVs; "
                              << "disabling normal mapping for unsupported mesh " << command.meshID << ".\n";
                    normalMapFallbackWarningLogged = true;
                }
            }

            instanceData[instanceHead] = command.objectSSBOSlot;
            cachedInstanceSlots.push_back(command.objectSSBOSlot);
            instanceHead += 1;
            preparedBatches.push_back(batch);
        };

        if (command.indexCount != 0)
        {
            appendBatch(command.firstIndex, command.indexCount, nullptr);
        }
        else if (!mesh->submeshes.empty())
        {
            for (size_t submeshIndex = 0; submeshIndex < mesh->submeshes.size(); ++submeshIndex)
            {
                const gts::rendering::SubmeshAssetData& submesh = mesh->submeshes[submeshIndex];
                const SubmeshMaterialRuntimeBinding*    submeshMaterial =
                    submeshIndex < command.submeshMaterials.size() ? &command.submeshMaterials[submeshIndex] : nullptr;
                appendBatch(submesh.firstIndex, submesh.indexCount, submeshMaterial);
            }
        }
        else
        {
            appendBatch(0, static_cast<uint32_t>(mesh->indices.size()), nullptr);
        }
    }

    const auto isWater = [](const PreparedBatch& batch)
    {
        return batch.material.shaderFamily == MaterialShaderFamily::Water;
    };
    firstWater = waterEnd = static_cast<uint32_t>(preparedBatches.size());
    if (std::ranges::any_of(preparedBatches, isWater))
    {
        // Keep the relative order of both opaque and depth-sorted transparent draws.
        const auto begin = preparedBatches.begin();
        const auto end   = preparedBatches.end();
        const auto water =
            std::stable_partition(begin,
                                  end,
                                  [&](const PreparedBatch& batch)
                                  {
                                      return !isWater(batch) && batch.renderQueue != RenderQueue::Transparent;
                                  });
        firstWater = static_cast<uint32_t>(water - begin);
        waterEnd   = static_cast<uint32_t>(std::stable_partition(water, end, isWater) - begin);
    }

    cachedBatchKey         = nextKey;
    batchCacheValid        = true;
    lastPreparedBatchCount = static_cast<uint32_t>(preparedBatches.size());
    lastInstanceSlotCount  = static_cast<uint32_t>(cachedInstanceSlots.size());
}
