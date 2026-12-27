#include "GtsModelRegistry.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <utility>
#include <variant>

#include "GtsModelResource.h"
#include "GtsObjModelImporter.h"
#include "GtsGltfModelImporter.h"
#include "GtsModelCookedLoading.h"
#include "GtsModelImportResult.h"
#include "RuntimeAssetPolicy.h"

namespace
{
    std::string extensionOf(const std::filesystem::path& path)
    {
        auto extension = path.extension().string();
        std::transform(extension.begin(),
                       extension.end(),
                       extension.begin(),
                       [](unsigned char c)
                       {
                           return static_cast<char>(std::tolower(c));
                       });
        return extension;
    }
} // namespace

GtsModelRequestResult GtsModelRegistry::requestModel(const GtsModelRequest& request)
{
    namespace fs = std::filesystem;
    using namespace gts::assets;
    const auto&                     path = request.path;
    std::vector<GtsModelDiagnostic> diagnostics;
    const auto                      failure = [&](const char* code, const std::string& message)
    {
        diagnostics.push_back({GtsModelDiagnosticSeverity::Error, code, message, path.string()});
        return GtsModelRequestResult({}, std::move(diagnostics));
    };
    if (path.empty())
        return failure("model.request.path", "Model request path is empty");
    std::error_code error;
    const auto      absolute = fs::absolute(path, error);
    if (error)
        return failure("model.request.path", error.message());
    const auto identity = fs::weakly_canonical(absolute, error);
    if (error)
        return failure("model.request.path", error.message());
    const auto extension      = extensionOf(identity);
    const bool explicitCooked = extension == ".gmesh" || extension == ".gmodel";
    if (!explicitCooked && !isRuntimeSourceMeshAssetPath(identity))
    {
        return failure("model.request.unsupported",
                       "Unsupported model input; expected .obj, .gltf, .glb, .gmesh or .gmodel");
    }

    // Evaluate policy on every request, before any cached source can be used.
    const bool            sourceAllowed = runtimeSourceAssetFallbackAllowed();
    std::vector<fs::path> candidates;
    if (explicitCooked)
        candidates.push_back(identity);
    else
    {
        candidates.push_back(expectedCookedModelAssetPath(identity));
        candidates.push_back(expectedCookedMeshAssetPath(identity));
    }

    const auto publish = [&](const fs::path&                 representation,
                             GtsModelHandle                  resource,
                             std::vector<GtsModelDiagnostic> loadDiagnostics,
                             bool                            cooked)
    {
        entries.emplace(EntryKey{identity, representation, cooked}, Entry{resource, loadDiagnostics});
        diagnostics.insert(diagnostics.end(), loadDiagnostics.begin(), loadDiagnostics.end());
        return GtsModelRequestResult(std::move(resource), std::move(diagnostics));
    };
    const auto reuse = [&](const Entry& entry)
    {
        diagnostics.insert(diagnostics.end(), entry.diagnostics.begin(), entry.diagnostics.end());
        return GtsModelRequestResult(entry.resource, std::move(diagnostics));
    };

    for (const auto& candidate : candidates)
    {
        const auto representation = fs::weakly_canonical(candidate, error);
        if (error)
            return failure("model.request.path", error.message());
        const auto cached = entries.find({identity, representation, true});
        const bool exists = fs::exists(candidate, error);
        if (error)
            return failure("model.request.path", error.message());
        if (!exists && cached == entries.end())
        {
            if (explicitCooked)
                return failure("model.cooked.missing", "Cooked model is missing: " + candidate.string());
            continue;
        }
        const auto& required = request.requiredCapabilities;
        if (cached != entries.end())
        {
            if (cached->second.resource->capabilities().satisfies(required))
                return reuse(cached->second);
            if (explicitCooked)
                return failure("model.request.capabilities", "Cached cooked model lacks required capabilities");
            continue;
        }
        // V1 cooked data is static. It has no manifest proving fidelity to a
        // glTF source, so it cannot replace that source's full definition.
        const bool staticCompatible =
            !required.animationHierarchies && !required.skinBindings && !required.animations &&
            (!required.hierarchy || extensionOf(candidate) == ".gmodel") && (explicitCooked || extension == ".obj");
        std::vector<GtsModelDiagnostic> loadDiagnostics;
        auto                            cooked = loadGtsCookedModel(representation, staticCompatible, loadDiagnostics);
        if (!cooked && loadDiagnostics.empty())
        {
            if (explicitCooked)
                return failure("model.request.capabilities",
                               "Static cooked content cannot satisfy required model capabilities");
            diagnostics.push_back(
                {GtsModelDiagnosticSeverity::Warning,
                 "model.cooked.incompatible",
                 "Static cooked artifact cannot preserve the requested definition/capabilities; skipping " +
                     candidate.string(),
                 identity.string()});
            continue;
        }
        if (!cooked)
        {
            diagnostics.insert(diagnostics.end(), loadDiagnostics.begin(), loadDiagnostics.end());
            return {{}, std::move(diagnostics)};
        }
        auto resource = std::visit(
            [&](auto& model)
            {
                return GtsModelHandle(new GtsModelResource(identity, std::move(model)));
            },
            *cooked);
        if (resource->capabilities().satisfies(required))
            return publish(representation, std::move(resource), std::move(loadDiagnostics), true);
        if (explicitCooked)
            return failure("model.request.capabilities", "Cooked model lacks required capabilities");
        diagnostics.push_back({GtsModelDiagnosticSeverity::Warning,
                               "model.cooked.incompatible",
                               "Cooked definition lacks required capabilities: " + candidate.string(),
                               identity.string()});
    }
    if (!sourceAllowed)
    {
        return failure("model.request.cooked_required",
                       "Runtime asset policy requires compatible cooked model data for '" + identity.string() +
                           "'; no compatible artifact is available. Source fallback is forbidden.");
    }
    if (const auto cached = entries.find({identity, identity, false}); cached != entries.end())
    {
        if (!cached->second.resource->capabilities().satisfies(request.requiredCapabilities))
        {
            return failure("model.request.capabilities", "Cached model does not satisfy required capabilities");
        }
        return reuse(cached->second);
    }
    // Internal canonical source dispatch; callers request models through the registry.
    const auto imported = runtimeSourceMeshFallbackSupported(identity) ? GtsObjModelImporter{}.importAsset({identity})
                                                                       : GtsGltfModelImporter{}.importAsset({identity});
    auto       loadDiagnostics = imported.diagnostics();
    if (!imported.succeeded())
    {
        diagnostics.insert(diagnostics.end(), loadDiagnostics.begin(), loadDiagnostics.end());
        return {{}, std::move(diagnostics)};
    }
    if (!imported.bundle()->model)
        return failure("model.request.no_model", "A model resource requires a primary model definition");

    for (const auto& mesh : imported.bundle()->model->meshes)
        for (const auto& primitive : mesh.primitives)
            if (primitive.cloth)
                return failure("model.cloth.cook_required", "Cloth requires cooking with the asset manifest");

    GtsModelHandle resource(new GtsModelResource(identity, *imported.bundle()));
    if (!resource->capabilities().satisfies(request.requiredCapabilities))
    {
        diagnostics.insert(diagnostics.end(), loadDiagnostics.begin(), loadDiagnostics.end());
        return failure("model.request.capabilities",
                       "Model does not satisfy required capabilities (geometry/hierarchy/animation hierarchies/skin "
                       "bindings/animations)");
    }
    return publish(identity, std::move(resource), std::move(loadDiagnostics), false);
}
