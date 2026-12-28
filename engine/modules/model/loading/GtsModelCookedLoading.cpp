#include "GtsModelCookedLoading.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <string>
#include <utility>
#include <variant>

#include "ModelBundleSerializer.h"
#include "CookedAssetEncoding.h"
#include "AssetSerializers.h"
#include "RuntimeAssetPolicy.h"
#include "GtsModelValidationMath.h"

using namespace gts::model::validation_detail;

namespace
{

    bool validPreparedMesh(const gts::rendering::MeshAssetData& mesh, std::string& error)
    {
        // The codec validates byte/count/index/range bounds. Model loading also
        // requires usable finite triangle geometry; no regeneration or repair.
        if (mesh.vertices.empty() || mesh.indices.empty() || mesh.indices.size() % 3 != 0)
        {
            error = "Prepared mesh must contain indexed triangle geometry";
            return false;
        }
        for (const auto& vertex : mesh.vertices)
        {
            if (!hasFiniteComponents(vertex.pos) || !hasFiniteComponents(vertex.normal) ||
                !hasFiniteComponents(vertex.tangent) || !hasFiniteComponents(vertex.color) ||
                !hasFiniteComponents(vertex.texCoord))
            {
                error = "Prepared mesh contains non-finite vertex data";
                return false;
            }
        }
        for (const auto& primitive : mesh.submeshes)
        {
            if (primitive.firstIndex % 3 != 0 || primitive.indexCount == 0 || primitive.indexCount % 3 != 0)
            {
                error = "Prepared mesh contains a malformed triangle range";
                return false;
            }
        }
        if (mesh.bounds.valid && (!hasFiniteComponents(mesh.bounds.min) || !hasFiniteComponents(mesh.bounds.max) ||
                                  glm::any(glm::greaterThan(mesh.bounds.min, mesh.bounds.max))))
        {
            error = "Prepared mesh contains invalid bounds";
            return false;
        }
        return true;
    }
} // namespace

std::optional<GtsCookedModel> loadGtsCookedModel(const std::filesystem::path&     path,
                                                 std::vector<GtsModelDiagnostic>& diagnostics)
{
    using namespace gts::rendering;
    auto fail = [&](const std::string& message) -> std::optional<GtsCookedModel>
    {
        diagnostics.push_back({GtsModelDiagnosticSeverity::Error, "model.cooked.invalid", message, path.string()});
        return {};
    };
    std::string error;
    if (gts::assets::isCookedMeshAssetPath(path))
    {
        GtsPreparedModelDefinition result;
        if (!MeshAssetSerializer::readFile(path, result.mesh, &error) || !validPreparedMesh(result.mesh, error))
            return fail(error);
        result.referenceDirectory      = path.parent_path();
        result.nodes.front().name      = result.mesh.debugName;
        result.nodes.front().meshIndex = 0;
        return result;
    }

    std::vector<uint8_t> bytes;
    if (!detail::readFileBytes(path, bytes, &error))
        return fail(error);
    try
    {
        // Parent pointers can be forward references; retain source ordering and reject cycles.
        // Bundle validation now handles the complete hierarchy in the codec.
        return deserializeModelBundle(bytes);
    }
    catch (const std::exception& exception)
    {
        return fail(exception.what());
    }
}
