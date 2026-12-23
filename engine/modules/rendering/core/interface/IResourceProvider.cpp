#include "IResourceProvider.h"

IResourceProvider::~IResourceProvider() = default;

const std::vector<gts::rendering::SubmeshAssetData>* IResourceProvider::getMeshSubmeshes(mesh_id_type)
{
    return nullptr;
}

void IResourceProvider::beginProceduralMeshUpdateBatch(uint32_t) {}

void IResourceProvider::endProceduralMeshUpdateBatch() {}

ProceduralMeshUploadMetrics IResourceProvider::takeProceduralMeshUploadMetrics()
{
    return {};
}

texture_id_type IResourceProvider::requestMemoryTexture(std::shared_ptr<const GtsDecodedImage>,
                                                        MaterialTextureRole,
                                                        const gts::rendering::TextureSamplerDesc&)
{
    return 0; // Explicitly unsupported by providers without memory texture realization.
}

texture_id_type IResourceProvider::requestMaterialFallbackTexture(MaterialTextureRole role)
{
    return requestTexture({}, textureColorSpaceForRole(role));
}
